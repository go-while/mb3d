{$push}
{$asmmode intel}
procedure NativeMobiusTpx(var x, y, z, w: Double; It: TPIteration3D);
var
  Numerator, Denominator: array[0..2] of Double;
  R, S, Den: Double;
  SavedCW, TargetCW: Word;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rax,It; mov r9,[rax+TIteration3D.PVar]
    mov rcx,x; mov rdx,y; mov r8,z

    // Spill the radii after FSQRT. Their squares and products can be
    // outside the Double exponent range even for finite, nonzero radii.
    fld qword ptr [rcx]; fmul st(0),st(0)
    fld qword ptr [rdx]; fmul st(0),st(0)
    faddp st(1),st(0); fsqrt; fstp R

    // First c*p+d, then a*p+b. Options run backwards from r10.
    lea r10,[r9-64]; lea r11,Denominator
  @Affine:
    fld qword ptr [r10]; fmul st(0),st(0)
    fld qword ptr [r10-8]; fmul st(0),st(0)
    faddp st(1),st(0); fsqrt; fstp S
    fld R; fmul S; ftst; fnstsw ax; test ah,$40; jnz @Polar
    fld qword ptr [r8]; fmul qword ptr [r10-16]
    fdivrp st(1),st(0); fld1; fsubrp st(1),st(0)  // 1 - z*W/(R*S)
    fld qword ptr [rcx]; fmul qword ptr [r10]
    fld qword ptr [rdx]; fmul qword ptr [r10-8]
    fsubp st(1),st(0); fmul st(0),st(1); fstp qword ptr [r11]
    fld qword ptr [r10]; fmul qword ptr [rdx]
    fld qword ptr [rcx]; fmul qword ptr [r10-8]
    faddp st(1),st(0); fmulp st(1),st(0); fstp qword ptr [r11+8]
    jmp @Height
  @Polar:
    fstp st(0)
    fld qword ptr [r8]; fchs; fmul qword ptr [r10-16]; fstp qword ptr [r11]
    fld qword ptr [r8]; fmul qword ptr [r10-16]; fstp qword ptr [r11+8]
  @Height:
    fld R; fmul qword ptr [r10-16]; fld S; fmul qword ptr [r8]
    faddp st(1),st(0); fstp qword ptr [r11+16]
    // Stock rounds each component both before and after translation.
    fld qword ptr [r11]; fadd qword ptr [r10-24]; fstp qword ptr [r11]
    fld qword ptr [r11+8]; fadd qword ptr [r10-32]; fstp qword ptr [r11+8]
    fld qword ptr [r11+16]; fadd qword ptr [r10-40]; fstp qword ptr [r11+16]
    lea rax,Numerator; cmp r11,rax; je @Divide

    // Compare the live norm, but divide by its stored Double below.
    fld qword ptr [r11]; fmul st(0),st(0)
    fld qword ptr [r11+8]; fmul st(0),st(0); faddp st(1),st(0)
    fld qword ptr [r11+16]; fmul st(0),st(0); faddp st(1),st(0)
    fst Den; fcomp qword ptr [r9]; fnstsw ax; test ah,$41; jnz @Pole
    lea r10,[r9-16]; lea r11,Numerator; jmp @Affine
  @Pole:
    fld qword ptr [r9+8]
    fst qword ptr [rcx]; fst qword ptr [rdx]; fstp qword ptr [r8]
    jmp @Restore
  @Divide:
    // r11 = numerator, r10 = denominator. Reuse R and S for R1 and R2.
    lea r10,Denominator
    fld1; fdiv Den; fstp Den
    fld qword ptr [r11]; fmul st(0),st(0)
    fld qword ptr [r11+8]; fmul st(0),st(0)
    faddp st(1),st(0); fsqrt; fstp R
    fld qword ptr [r10]; fmul st(0),st(0)
    fld qword ptr [r10+8]; fmul st(0),st(0)
    faddp st(1),st(0); fsqrt; fstp S
    fld R; fmul S; ftst; fnstsw ax; test ah,$40; jnz @PolarQuotient
    fld qword ptr [r11+16]; fmul qword ptr [r10+16]
    fdivrp st(1),st(0); fld1; faddp st(1),st(0)
    fld qword ptr [r11]; fmul qword ptr [r10]
    fld qword ptr [r11+8]; fmul qword ptr [r10+8]
    faddp st(1),st(0); fmul Den; fmul st(0),st(1); fstp qword ptr [rcx]
    fld qword ptr [r10]; fmul qword ptr [r11+8]
    fld qword ptr [r11]; fmul qword ptr [r10+8]
    fsubp st(1),st(0); fmul Den; fmulp st(1),st(0); fstp qword ptr [rdx]
    jmp @QuotientZ
  @PolarQuotient:
    fstp st(0)
    fld qword ptr [r11+16]; fmul qword ptr [r10+16]; fstp qword ptr [rcx]
    fld qword ptr [r11+16]; fchs; fmul qword ptr [r10+16]; fstp qword ptr [rdx]
  @QuotientZ:
    fld S; fmul qword ptr [r11+16]; fld R; fmul qword ptr [r10+16]
    fsubp st(1),st(0); fmul Den; fstp qword ptr [r8]
  @Restore:
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r8','r9','r10','r11'];
end;
{$pop}

procedure Nativee3Dtess(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  K: PDouble;
  X0, Y0, Z0, Inner, Outer, Hi, Lo, Next, Width, Largest: Double;
  Level, Axis, Depth: Integer;

  procedure MapShell(var A, B, C: Double);
  begin
    A := (A - (Hi + Lo) * (Largest / A) * K[0]) * K[1] * Inner / Width;
    B := B / Width;
    C := C / Width;
    B := (K[0] - NearestIFS(B + K[0]) + B) * K[1] * Inner;
    C := (K[0] - NearestIFS(C + K[0]) + C) * K[1] * Inner;
  end;

begin
  P := It^.PVar;
  K := PDouble(P);
  Outer := OptionD(P, 40);
  Inner := OptionD(P, 48);
  X0 := OptionD(P, 16);
  Y0 := OptionD(P, 24);
  Z0 := OptionD(P, 32);
  x := x * OptionD(P, 56) + X0;
  y := y * OptionD(P, 56) + Y0;
  z := z * OptionD(P, 56) + Z0;
  case OptionI(P, 60) of
    1: Lo := K[0];
    2: Lo := K[2];
    3: Lo := K[3];
    else Lo := 1;
  end;
  Hi := (Lo + 1) * Lo;
  Depth := OptionI(P, 64);
  Level := 1;
  Largest := Abs(x);
  Axis := 0;
  if Abs(y) >= Largest then begin Axis := 1; Largest := Abs(y); end;
  if Abs(z) >= Largest then begin Axis := 2; Largest := Abs(z); end;
  repeat
    Width := Hi - Lo;
    if (Largest < Hi) and (Largest >= Lo) then
    begin
      case Axis of
        0: MapShell(x, y, z);
        1: MapShell(y, x, z);
        2: MapShell(z, y, x);
      end;
      Break;
    end;
    Next := (Hi - Lo) * K[0] + Hi;
    Lo := Hi;
    Hi := Next;
    Inc(Level);
  until (Level > Depth) or (Hi - Lo < K[4]);
  x := x * Outer - X0;
  y := y * Outer - Y0;
  z := z * Outer - Z0;
end;

procedure NativeIFStess(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  K: PDouble;
  A, B, C, U, V, SN, CS, SignY, Atom, Dispersion, Scale: Double;
  Variation, Depth: Integer;
  I: Cardinal;
begin
  P := It^.PVar;
  K := PDouble(P);
  x := x + OptionD(P, 16);
  y := y + OptionD(P, 24);
  z := z + OptionD(P, 32);
  A := x;
  B := y;
  C := z;
  Scale := OptionD(P, 40);
  Dispersion := OptionD(P, 48);
  Atom := OptionD(P, 56);
  Variation := OptionI(P, 72);
  Depth := OptionI(P, 68);
  SinCosD(OptionD(P, 64) * K[2], SN, CS);
  if (Abs(A) < Atom) and ((Abs(B) >= Atom) or (Abs(C) >= Atom)) then
  begin
    I := 0;
    repeat
      if Variation >= 4 then
      begin
        SignY := Abs(B);
        if SignY <> 0 then SignY := SignY / B;
        U := B - SignY * Dispersion;
        V := C - Dispersion * K[0];
        if SignY < 0 then
        begin
          B := U * CS + V * SN;
          C := -U * SN + V * CS;
        end
        else
        begin
          B := U * CS - V * SN;
          C := U * SN + V * CS;
        end;
      end
      else
      begin
        SignY := 1;
        if C > B then
        begin
          C := C - Dispersion * K[1];
          SignY := -1;
        end
        else B := B - Dispersion * K[1];
        U := -B * SN - C * CS;
        V := B * CS - C * SN;
        B := U;
        C := V;
        if SignY < 0 then
        case Variation of
          1: begin B := -U; C := -V; end;
          2: begin B := V; C := U; end;
          3: begin B := -V; C := -U; end;
        end;
      end;
      B := B / K[1];
      C := C / K[1];
      if (Abs(B) < Atom) and (Abs(C) < Atom) then
      begin
        A := A / K[1];
        y := B;
        z := C;
        Break;
      end;
      // The formula reads the upper word of its 8-byte integer slot for
      // the depth limit, then the whole slot as a double on failure.
      if (I >= PCardinal(PByte(P) + 28)^) or (I >= Cardinal(Depth)) or
         (I >= 50) then
      begin
        x := K[3] * x;
        y := K[3] * y;
        z := K[3] * z;
        Exit;
      end;
      Inc(I);
      A := A / K[1];
    until False;
  end;
  x := A * Scale - OptionD(P, 16);
  y := y * Scale - OptionD(P, 24);
  z := z * Scale - OptionD(P, 32);
end;

{$push}
{$asmmode intel}
procedure NativeTetraFoldingPow2(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  M: array[0..8] of Single;
  I, First, Second, Pass, Flip: Integer;
  SavedCW, TargetCW: Word;
begin
  P := It^.PVar;
  for I := 0 to 8 do M[I] := OptionS(P, 60 + I * 4);
  case OptionI(P, 96) of
    0: begin First := 2; Second := 1; end;
    1: begin First := 1; Second := 2; end;
    2: begin First := 0; Second := 1; end;
    else begin First := 1; Second := 0; end;
  end;
  for Pass := 0 to 3 do
  begin
    case Pass of
      0: Flip := -1;
      2: Flip := Second;
      else Flip := First;
    end;
    if Flip >= 0 then
      for I := 0 to 8 do
        if ((I div 3) = Flip) xor ((I mod 3) = Flip) then M[I] := -M[I];

    // Stock stores only the three outputs of a complete fold pass.
    // Keep both rotations, the fold and the first pass gain on x87.
    asm
      mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
      mov rcx,x; mov rdx,y; mov r8,z; mov r9,P; lea r10,M
      fld qword ptr [r8]; fld qword ptr [rdx]; fld qword ptr [rcx]
      fld st(0); fmul dword ptr [r10+24]
      fld st(2); fmul dword ptr [r10+28]; faddp st(1),st(0)
      fld st(3); fmul dword ptr [r10+32]; faddp st(1),st(0)
      fld st(1); fmul dword ptr [r10]
      fld st(3); fmul dword ptr [r10+4]; faddp st(1),st(0)
      fld st(4); fmul dword ptr [r10+8]; faddp st(1),st(0)
      fxch st(2); fmul dword ptr [r10+12]
      fxch st(3); fmul dword ptr [r10+16]; faddp st(3),st(0)
      fxch st(3); fmul dword ptr [r10+20]; faddp st(2),st(0)

      // Stack is A, B, C. Fold A, then multiply by the transpose.
      cmp dword ptr [r9-100],1; je @Tglad
      fsub qword ptr [r9-56]; fabs; fchs; fadd qword ptr [r9-56]
      jmp @Gain
    @Tglad:
      fld st(0); fadd qword ptr [r9-56]; fabs
      fld st(1); fsub qword ptr [r9-56]; fabs; fchs
      faddp st(1),st(0); fsubp st(1),st(0); fchs
    @Gain:
      cmp Flip,0; jge @Transpose
      fmul qword ptr [r9-108]
    @Transpose:
      fld st(0); fmul dword ptr [r10+8]
      fld st(2); fmul dword ptr [r10+20]; faddp st(1),st(0)
      fld st(3); fmul dword ptr [r10+32]; faddp st(1),st(0)
      fld st(1); fmul dword ptr [r10]
      fld st(3); fmul dword ptr [r10+12]; faddp st(1),st(0)
      fld st(4); fmul dword ptr [r10+24]; faddp st(1),st(0)
      fxch st(2); fmul dword ptr [r10+4]
      fxch st(3); fmul dword ptr [r10+16]; faddp st(3),st(0)
      fxch st(3); fmul dword ptr [r10+28]; faddp st(2),st(0)
      fstp qword ptr [rcx]; fstp qword ptr [rdx]; fstp qword ptr [r8]
      fnclex; fldcw SavedCW
    end ['rcx','rdx','r8','r9','r10'];
  end;

  // R = x*x + (y*y + HRadius) stays live through the comparison,
  // both divisions and FSQRT. Round only after adding the Julia terms.
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rcx,x; mov rdx,y; mov r8,z; mov r9,P; mov r10,It
    fld qword ptr [rcx]; fmul st(0),st(0)
    fld qword ptr [rdx]; fmul st(0),st(0)
    fld qword ptr [r9-40]; faddp st(1),st(0); faddp st(1),st(0)
    fldz; fcomp st(1); fnstsw ax
    test ah,$40; jnz @JuliaOnly        // zero or unordered
    test ah,$01; jz @NegativeRadius   // 0 > R

    fld qword ptr [rcx]; fmul st(0),st(0)
    fld qword ptr [rdx]; fmul st(0),st(0); fchs; faddp st(1),st(0)
    fmul qword ptr [r9-16]
    fld qword ptr [r9-48]; fld qword ptr [r8]; fmul st(0),st(0)
    fdiv st(0),st(3); fchs; faddp st(1),st(0)
    fmulp st(1),st(0); fadd qword ptr [r10+TIteration3D.J1]

    fld qword ptr [rcx]; fmul qword ptr [rdx]; fmul qword ptr [r9-24]
    fld qword ptr [r9-48]; fld qword ptr [r8]; fmul st(0),st(0)
    fdiv st(0),st(4); fchs; faddp st(1),st(0)
    fmulp st(1),st(0); fadd qword ptr [r10+TIteration3D.J2]

    fld qword ptr [r8]; fld st(3); fsqrt; fmulp st(1),st(0)
    fmul qword ptr [r9-32]; fadd qword ptr [r10+TIteration3D.J3]
    jmp @Store
  @NegativeRadius:
    fldz; fldz; fldz; jmp @Store
  @JuliaOnly:
    fld qword ptr [r10+TIteration3D.J1]
    fld qword ptr [r10+TIteration3D.J2]
    fld qword ptr [r10+TIteration3D.J3]
  @Store:
    fstp qword ptr [r8]; fstp qword ptr [rdx]; fstp qword ptr [rcx]
    fstp st(0)
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r8','r9','r10'];
end;
{$pop}
