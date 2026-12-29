{ The original entry points use the i386 register ABI. Keep the public
  callback types, including the separate var arguments, on other CPUs. }

procedure CalcSmoothIterations(PIt3D: TPIteration3D; n: Integer);
var
  Current, Previous, Half, Eps: Double;
  StopLog, Multiplier, CountValue: Single;
  Count: Integer;
  PrevBits: Cardinal;
  TargetCW, SavedCW: Word;
begin
  with ExtIteration(PIt3D)^ do
  begin
    Count := ItResultI;
    SmoothItD := Count;
    Current := Rout;
    Previous := Rold;
    PrevBits := PCardinal(PByte(@Previous) + 4)^;
    if PInteger(PByte(@Current)+4)^ <= $3FF00000 then Exit;
    StopLog := LNRStop;
    Multiplier := fHln[n];
    Half := s05;
    Eps := d1em100;
    {$push}
    {$asmmode intel}
    asm
      mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
      fldln2; fld Current; fyl2x; fmul Half
      fldln2; fxch st(1); fyl2x
      cmp PrevBits,$3FF00000
      jae @@interpolate
      fmul Multiplier
      fild Count; fadd StopLog; fsubrp st(1),st(0)
      jmp @@store
    @@interpolate:
      fldln2; fld Previous; fyl2x; fmul Half
      fldln2; fxch st(1); fyl2x
      fsubr st(0),st(1)
      fld StopLog; fsubrp st(2),st(0)
      fadd Eps; fdivp st(1),st(0); fiadd Count
    @@store:
      fstp CountValue
      fnclex; fldcw SavedCW
    end;
    {$pop}
    SmoothItD := CountValue;
  end;
end;

function BoxFold(V, F: Double): Double; inline;
begin
  // Match HybridCube and HybridCubeDE, including the two roundings
  // inside the fold. A clamp changes later iterations of Bulbox.
  Result := Abs(V + F) - (Abs(V - F) + V);
end;

// Headroom for both additions in the fold. Scaling the input by 1/4
// also works for Folding Int Pow, which stores the result before power.
const LargeFold = 4.0e307;

{$if defined(CPUX86_64) and defined(WIN64)}
// For an extreme coordinate even Abs(V - F) + V can exceed MaxDouble.
// Keep all three folds in x87 registers through the scale and the Julia
// addition. The result can be small even if a fold or product is huge.
procedure WideBoxStep(var x, y, z: Double; WAddr: PDouble; It: TPIteration3D);
var
  PX, PY, PZ, PJ: PDouble;
  Params: Pointer;
  SavedEnv: array[0..27] of Byte;
  TargetCW: Word;
begin
  PX := @x;
  PY := @y;
  PZ := @z;
  PJ := @It^.J1;
  Params := It^.PVar;
  {$push}
  {$asmmode intel}
  asm
    mov rcx,PX
    mov rdx,PY
    mov r8,PZ
    mov r11,WAddr
    mov r9,Params
    mov r10,PJ
    lea rax,SavedEnv
    fnstenv [rax]
    mov TargetCW,$027F
    fldcw TargetCW

    fld qword ptr [rcx]
    fsub qword ptr [r9-40]
    fabs
    fadd qword ptr [rcx]
    fld qword ptr [rcx]
    fadd qword ptr [r9-40]
    fabs
    fsubrp st(1),st(0)
    fld qword ptr [rdx]
    fsub qword ptr [r9-40]
    fabs
    fadd qword ptr [rdx]
    fld qword ptr [rdx]
    fadd qword ptr [r9-40]
    fabs
    fsubrp st(1),st(0)
    fld qword ptr [r8]
    fsub qword ptr [r9-40]
    fabs
    fadd qword ptr [r8]
    fld qword ptr [r8]
    fadd qword ptr [r9-40]
    fabs
    fsubrp st(1),st(0)                 // Z, Y, X

    fld st(0)
    fmul st(0),st(1)
    fld st(2)
    fmul st(0),st(3)
    faddp
    fld st(3)
    fmul st(0),st(4)
    faddp                               // R2, Z, Y, X
    fcom qword ptr [r9-32]
    fnstsw ax
    test ah,1
    jz @@outside
    fstp st(0)
    fld qword ptr [r9-24]
    jmp @@scale
  @@outside:
    fld1
    fcom st(1)
    fnstsw ax
    test ah,1
    jnz @@unit
    fstp st(0)
    fdivr qword ptr [r9-16]
    jmp @@scale
  @@unit:
    fcompp
    fld qword ptr [r9-16]
  @@scale:
    test r11,r11
    jz @@coords
    fld qword ptr [r11]
    fmul st(0),st(1)
    fstp qword ptr [r11]
  @@coords:
    fmul st(3),st(0)
    fmul st(2),st(0)
    fmulp
    fadd qword ptr [r10+16]
    fstp qword ptr [r8]
    fadd qword ptr [r10+8]
    fstp qword ptr [rdx]
    fadd qword ptr [r10]
    fstp qword ptr [rcx]
    lea rax,SavedEnv
    fldenv [rax]
  end ['rax','rcx','rdx','r8','r9','r10','r11'];
  {$pop}
end;
{$endif}

procedure BoxStep(var x, y, z: Double; WAddr: PDouble; It: TPIteration3D); inline;
var
  F, R2, Factor: Double;
begin
  with It^ do
  begin
    F := OptionD(PVar, 40);
    {$if defined(CPUX86_64) and defined(WIN64)}
    if (Abs(x) > LargeFold) or (Abs(y) > LargeFold) or
       (Abs(z) > LargeFold) or (Abs(F) > LargeFold) then
    begin
      WideBoxStep(x, y, z, WAddr, It);
      Exit;
    end;
    {$endif}
    x := BoxFold(x, F);
    y := BoxFold(y, F);
    z := BoxFold(z, F);
    R2 := Sqr(z) + Sqr(y) + Sqr(x);
    if R2 < OptionD(PVar, 32) then Factor := OptionD(PVar, 24)
    else if R2 < 1 then Factor := OptionD(PVar, 16) / R2
    else Factor := OptionD(PVar, 16);
    if WAddr <> nil then WAddr^ := WAddr^ * Factor;
    x := x * Factor + J1;
    y := y * Factor + J2;
    z := z * Factor + J3;
  end;
end;

{$if defined(CPUX86_64) and defined(WIN64) and not defined(MB3D_PORTABLE_FOLD)}
const
  CubeAbs: array[0..1] of QWord = ($7FFFFFFFFFFFFFFF, $7FFFFFFFFFFFFFFF);
  CubeLarge: array[0..1] of Double = (LargeFold, LargeFold);
  CubeOne: Double = 1.0;

{$push}
{$asmmode intel}
procedure PackedBoxStep(var x, y, z: Double; WAddr: PDouble; It: TPIteration3D); assembler; nostackframe;
asm
  // Win64 leaf. Only pack the renderer's coordinates immediately before C1.
  // Leave all five arguments intact for a tail jump to BoxStep.
  mov rax,[rsp+40]
  lea r11,[rax-32]
  cmp rcx,r11
  jne @Portable
  lea r11,[rax-24]
  cmp rdx,r11
  jne @Portable
  lea r11,[rax-16]
  cmp r8,r11
  jne @Portable
  mov r10,[rax+TIteration3D.PVar]
  // Keep the sequential stores of BoxStep if options overlap the vector.
  lea r11,[r10-40]
  cmp r11,rax
  jae @Fold
  lea r11,[r10-8]
  cmp r11,rcx
  ja @Portable
@Fold:
  movupd xmm0,[rcx]
  movsd xmm1,qword ptr [r8]
  movhpd xmm1,qword ptr [r10-40]
  movapd xmm4,xmm1
  movupd xmm5,[rip+CubeAbs]
  movupd xmm3,[rip+CubeLarge]
  // Any unordered or oversized lane goes through BoxStep's wide check.
  andpd xmm4,xmm5
  cmpnlepd xmm4,xmm3
  movapd xmm2,xmm0
  andpd xmm2,xmm5
  cmpnlepd xmm2,xmm3
  orpd xmm4,xmm2
  movmskpd r11d,xmm4
  test r11d,r11d
  jnz @Portable

  // Abs(V + F) - (Abs(V - F) + V), rounded at each operation.
  movapd xmm2,xmm1
  unpckhpd xmm2,xmm2
  movapd xmm3,xmm0
  addpd xmm3,xmm2
  andpd xmm3,xmm5
  movapd xmm4,xmm0
  subpd xmm4,xmm2
  andpd xmm4,xmm5
  addpd xmm4,xmm0
  subpd xmm3,xmm4
  movapd xmm0,xmm1
  addsd xmm0,xmm2
  andpd xmm0,xmm5
  movapd xmm4,xmm1
  subsd xmm4,xmm2
  andpd xmm4,xmm5
  addsd xmm4,xmm1
  subsd xmm0,xmm4

  // Sum (Z^2 + Y^2) + X^2. Both comparisons are strictly less than.
  movapd xmm1,xmm0
  mulsd xmm1,xmm1
  movapd xmm4,xmm3
  mulpd xmm4,xmm4
  movapd xmm5,xmm4
  unpckhpd xmm5,xmm5
  addsd xmm1,xmm5
  addsd xmm1,xmm4
  ucomisd xmm1,qword ptr [r10-32]
  jp @Portable
  jb @Small
  movsd xmm2,qword ptr [r10-16]
  comisd xmm1,qword ptr [rip+CubeOne]
  jae @Scale
  divsd xmm2,xmm1
  jmp @Scale
@Small:
  movsd xmm2,qword ptr [r10-24]
@Scale:
  // Check the optional derivative before the first store. A nonstandard
  // WAddr may alias a coordinate, in which case BoxStep must do the fold.
  test r9,r9
  jz @Coords
  lea r11,[rax-8]
  cmp r9,r11
  jne @Portable
  movsd xmm4,qword ptr [r9]
  mulsd xmm4,xmm2
  movsd qword ptr [r9],xmm4
@Coords:
  unpcklpd xmm2,xmm2
  mulpd xmm3,xmm2
  movupd xmm5,[rax+TIteration3D.J1]
  addpd xmm3,xmm5
  movupd [rcx],xmm3
  mulsd xmm0,xmm2
  addsd xmm0,qword ptr [rax+TIteration3D.J3]
  movsd qword ptr [r8],xmm0
  jmp @Done
@Portable:
  jmp BoxStep
@Done:
end;

// Win64 passes var w as its address in R9. Regular hybrids leave w alone.
procedure HybridCube(var x, y, z, w: Double; PIteration3D: TPIteration3D); assembler; nostackframe;
asm
  xor r9d,r9d
  jmp PackedBoxStep
end;

procedure HybridCubeDE(var x, y, z, w: Double; PIteration3D: TPIteration3D); assembler; nostackframe;
asm
  jmp PackedBoxStep
end;
{$pop}
{$else}
procedure HybridCube(var x, y, z, w: Double; PIteration3D: TPIteration3D);
begin
  BoxStep(x, y, z, nil, PIteration3D);
end;

procedure HybridCubeDE(var x, y, z, w: Double; PIteration3D: TPIteration3D);
begin
  BoxStep(x, y, z, @w, PIteration3D);
end;
{$endif}

procedure HybridItTricorn(var x, y, z, w: Double; PIteration3D: TPIteration3D);
var
  OldX: Double;
begin
  with PIteration3D^ do
  begin
    OldX := x;
    x := x*x - (y*y + z*z) + J1;
    y := 2 * OldX * y + J2;
    z := OldX * z * OptionD(PVar, 16) + J3 * OptionD(PVar, 24);
  end;
end;

procedure HybridFloatPow(var x, y, z, w: Double; PIteration3D: TPIteration3D);
var
  P, Radius, ST, CT, SP, CP: Double;
begin
  with PIteration3D^ do
  begin
    P := OptionD(PVar, 16);
    SinCosD(P * ArcTan2(y, x), ST, CT);
    SinCosD(P * ArcTan2(z, Sqrt(Sqr(x) + Sqr(y))), SP, CP);
    Radius := Power(Rout, P * 0.5);
    x := CT * CP * Radius + J1;
    y := ST * CP * Radius + J2;
    z := SP * Radius * OptionD(PVar, 24) + J3;
  end;
end;

procedure SinePower2(var x, y, z: Double; It: TPIteration3D;
  ZMultiplier, Scale: Double); inline;
var
  SX, SY, R, A: Double;
begin
  with It^ do
  begin
    SX := x*x;
    SY := y*y;
    R := SX + SY;
    // At the pole the azimuth is undefined. As for powers 3..8, keep
    // the horizontal contribution zero instead of propagating 0/0.
    if R = 0 then A := 0 else A := (R - z*z) / R;
    z := 2 * z * ZMultiplier * Sqrt(R) * Scale + J3;
    y := 2 * x * y * A * Scale + J2;
    x := (SX - SY) * A * Scale + J1;
  end;
end;

procedure HybridItIntPow2(var x, y, z, w: Double; PIteration3D: TPIteration3D);
begin
  SinePower2(x, y, z, PIteration3D, OptionD(PIteration3D^.PVar, 16), 1);
end;

procedure HybridItIntPow2scale(var x, y, z, w: Double; PIteration3D: TPIteration3D);
{$if defined(CPUX86_64) and defined(WIN64)}
var
  PX, PY, PZ, PJ: PDouble;
  Scale: Double;
  TargetCW: Word;
  SavedEnv: array[0..27] of Byte;
begin
  PX := @x;
  PY := @y;
  PZ := @z;
  PJ := @PIteration3D^.J1;
  Scale := OptionD(PIteration3D^.PVar, 72);
  {$push}
  {$asmmode intel}
  asm
    mov rcx,PX
    mov rdx,PY
    mov r8,PZ
    mov r9,PJ
    lea rax,SavedEnv
    fnstenv [rax]
    mov TargetCW,$027F
    fldcw TargetCW

    // Keep the scaled inputs and all intermediate exponents on the x87.
    fld qword [r8]
    fld qword [rdx]
    fld qword [rcx]
    fld Scale
    fld1
    fdivrp st(1),st(0)
    fmul st(3),st(0)
    fmul st(2),st(0)
    fmulp st(1),st(0)       // X,Y,Z
    fld st(1)
    fmul st(0),st(2)
    fld st(1)
    fmul st(0),st(2)
    fld st(0)
    fadd st(0),st(2)        // R,XX,YY,X,Y,Z
    fld st(0)
    fsqrt
    fmul st(0),st(6)
    fadd st(0),st(0)
    fchs
    fmul Scale
    fadd qword [r9+16]
    fstp qword [r8]
    fld st(5)
    fmulp st(6),st(0)
    fld st(0)
    fsubrp st(6),st(0)      // R,XX,YY,X,Y,R-ZZ
    fdivp st(5),st(0)       // XX,YY,X,Y,A (Win32 divides even at R=0)
    fsubrp st(1),st(0)
    fmul st(0),st(3)
    fmul Scale
    fadd qword [r9]
    fstp qword [rcx]        // X,Y,A
    fmulp st(1),st(0)
    fmulp st(1),st(0)
    fadd st(0),st(0)
    fmul Scale
    fadd qword [r9+8]
    fstp qword [rdx]
    fldenv [rax]            // Restore caller control and sticky exception flags.
  end ['rax','rcx','rdx','r8','r9'];
  {$pop}
end;
{$else}
var
  Scale, Inv: Double;
begin
  Scale := OptionD(PIteration3D^.PVar, 72);
  Inv := 1 / Scale;
  x := x * Inv;
  y := y * Inv;
  z := z * Inv;
  SinePower2(x, y, z, PIteration3D, -1, Scale);
end;
{$endif}

// Integer powers use the original Cartesian polynomials. The small
// denominator adjustment is the constant at PVar + 24 in the x87 code.
procedure HybridItIntPow3(var x, y, z, w: Double; PIteration3D: TPIteration3D);
var
  SX, SY, SZ, R, A: Double;
begin
  with PIteration3D^ do
  begin
    SX := x*x;
    SY := y*y;
    SZ := z*z;
    R := SX + SY;
    A := 1 - 3 * SZ / (R + d1em100);
    x := A * (SX - 3*SY) * x + J1;
    y := A * (3*SX - SY) * y + J2;
    z := J3 - (SZ - 3*R) * z * OptionD(PVar, 16);
  end;
end;

procedure HybridItIntPow4(var x, y, z, w: Double; PIteration3D: TPIteration3D);
var
  SX, SY, SZ, R, A: Double;
begin
  with PIteration3D^ do
  begin
    SX := x*x;
    SY := y*y;
    SZ := z*z;
    R := SX + SY;
    A := 1 + SZ * (SZ - 6*R) / (R*R + d1em100);
    y := A * x * (SX - SY) * 4 * y + J2;
    x := A * (SX * (SX - 6*SY) + SY*SY) + J1;
    z := Sqrt(R) * (R - SZ) * z * 4 * OptionD(PVar, 16) + J3;
  end;
end;

procedure HybridIntP5(var x, y, z, w: Double; PIteration3D: TPIteration3D);
var
  SX, SY, SZ, R, A: Double;
begin
  with PIteration3D^ do
  begin
    SX := x*x;
    SY := y*y;
    SZ := z*z;
    R := SX + SY;
    A := 1 + 5 * (SZ*SZ - 2*R*SZ) / (R*R + d1em100);
    y := (5*Sqr(SX) - SY * (10*SX - SY)) * A * y + J2;
    x := A * x * (SX * (SX - 10*SY) + 5*Sqr(SY)) + J1;
    z := (SZ * (SZ - 10*R) + 5*Sqr(R)) * z * OptionD(PVar, 16) + J3;
  end;
end;

procedure HybridIntP6(var x, y, z, w: Double; PIteration3D: TPIteration3D);
var
  SX, SY, SZ, R, RR, A: Double;
begin
  with PIteration3D^ do
  begin
    SX := x*x;
    SY := y*y;
    SZ := z*z;
    R := SX + SY;
    RR := R*R;
    A := 1 - SZ * (SZ * (SZ - 15*R) + 15*RR) / (RR*R + d1em100);
    y := (SX * (3*SX - 10*SY) + 3*Sqr(SY)) * A * y * x * 2 + J2;
    x := A * (SX*SX * (SX - 15*SY) + SY*SY * (15*SX - SY)) + J1;
    z := (SZ * (3*SZ - 10*R) + 3*RR) * Sqrt(R) * z * OptionD(PVar, 16) * 2 + J3;
  end;
end;

procedure HybridIntP7(var x, y, z, w: Double; PIteration3D: TPIteration3D);
var
  SX, SY, SZ, R, RR, A: Double;
begin
  with PIteration3D^ do
  begin
    SX := x*x;
    SY := y*y;
    SZ := z*z;
    R := SX + SY;
    RR := R*R;
    A := 1 - 7 * (SZ * (SZ * (SZ - 5*R) + 3*RR)) / (RR*R + d1em100);
    y := (SX * (SX * (7*SX - 35*SY) + 21*Sqr(SY)) - SY*SY*SY) * A * y + J2;
    x := A * x * (SX * (SX * (SX - 21*SY) + 35*Sqr(SY)) - 7*(SY*SY*SY)) + J1;
    z := J3 - (SZ*SZ*SZ - 7*R * (SZ * (3*SZ - 5*R) + RR)) * z * OptionD(PVar, 16);
  end;
end;

procedure HybridIntP8(var x, y, z, w: Double; PIteration3D: TPIteration3D);
{$if defined(CPUX86_64) and defined(WIN64)}
var
  XAddr, YAddr, ZAddr, JuliaAddr: PDouble;
  Params: Pointer;
  SavedCW, TargetCW: Word;
begin
  XAddr := @x;
  YAddr := @y;
  ZAddr := @z;
  JuliaAddr := @PIteration3D^.J1;
  Params := PIteration3D^.PVar;
  {$push}
  {$asmmode intel}
  asm
    mov   rax, XAddr
    mov   rdx, YAddr
    mov   rcx, ZAddr
    mov   r8, JuliaAddr
    mov   r9, Params             // Unbiased PVar (i386 EDI was PVar + 88)
    mov   TargetCW, $027F        // 53-bit precision, extended exponent, nearest
    fnstcw SavedCW
    fldcw TargetCW

    fld   qword [rax]
    fmul  st(0), st(0)
    fld   qword [rdx]
    fmul  st(0), st(0)
    fld   qword [rcx]
    fmul  st(0), st(0)           // sz, sy, sx
    fld   st(2)
    fadd  st(0), st(2)           // r = sx + sy
    fld   st(0)
    fmul  st(0), st(1)
    fld   st(2)
    fmul  st(0), st(0)           // zz, rr, r, sz, sy, sx

    fld   st(2)
    fmul  st(0), st(4)
    fmul  qword [r9 + 144]       // 6
    fsubr st(0), st(1)
    fadd  st(0), st(2)           // zz - 6*(r*sz) + rr
    fld   st(4)
    fsub  st(0), st(4)           // sz - r
    fmulp st(1), st(0)
    fld   st(3)
    fsqrt
    fmulp st(1), st(0)
    fmul  qword [rcx]
    fmul  qword [r9 + 160]       // 8
    fmul  qword [r9 - 16]        // Z multiplier
    fchs
    fadd  qword [r8 + 16]
    fstp  qword [rcx]            // zz, rr, r, sz, sy, sx

    fld   st(0)
    fadd  st(0), st(2)
    fmulp st(3), st(0)
    fld   st(1)
    fmul  qword [r9 + 208]       // 70
    fadd  st(0), st(1)
    fmulp st(1), st(0)
    fxch  st(2)
    fmulp st(3), st(0)
    fxch  st(2)
    fmul  qword [r9 + 192]       // 28
    fsubp st(1), st(0)
    fxch  st(1)
    fmul  st(0), st(0)
    fadd  qword [r9 + 24]        // rr*rr + table epsilon
    fdivp st(1), st(0)
    fadd  qword [r9 + 32]        // a, sy, sx

    fld   st(1)
    fmul  qword [r9 + 152]       // 7
    fld   st(3)
    fmul  qword [r9 + 152]
    fsub  st(0), st(3)
    fld   st(4)
    fsubr st(2), st(0)           // sx, 7*sx - sy, sx - 7*sy, a, sy, sx
    fmul  st(0), st(0)
    fmul  st(2), st(0)
    fld   st(4)
    fmul  st(0), st(0)
    fmul  st(2), st(0)
    fxch  st(2)
    faddp st(3), st(0)
    fxch  st(2)
    fmul  qword [r9 + 160]
    fmul  qword [rax]
    fmul  qword [rdx]
    fmul  st(0), st(3)
    fadd  qword [r8 + 8]
    fstp  qword [rdx]            // yy, xx, a, sy, sx

    fld   st(1)
    fmul  qword [r9 + 208]
    fadd  st(0), st(1)
    fmul  st(0), st(1)
    fxch  st(1)
    fadd  st(0), st(2)
    fmulp st(4), st(0)
    fxch  st(4)
    fmulp st(3), st(0)
    fmul  st(0), st(0)
    faddp st(3), st(0)
    fxch  st(1)
    fmul  qword [r9 + 192]
    fsubp st(2), st(0)
    fmulp st(1), st(0)
    fadd  qword [r8]
    fstp  qword [rax]

    fnclex
    fldcw SavedCW
  end ['rax', 'rdx', 'rcx', 'r8', 'r9'];
  {$pop}
end;
{$else}
var
  SX, SY, SZ, XX, YY, ZZ, R, RR, A: Double;
begin
  with PIteration3D^ do
  begin
    SX := x*x;
    SY := y*y;
    SZ := z*z;
    R := SX + SY;
    RR := R*R;
    XX := SX*SX;
    YY := SY*SY;
    ZZ := SZ*SZ;
    z := J3 - (SZ - R) * (ZZ - 6*(R*SZ) + RR) * Sqrt(R) * z * 8 * OptionD(PVar, 16);
    A := 1 + ((70*RR + ZZ) * ZZ - 28 * (SZ * (R * (ZZ + RR)))) / (RR*RR + d1em100);
    y := (YY * (7*SX - SY) + XX * (SX - 7*SY)) * 8 * x * y * A + J2;
    x := (XX*XX + YY * (70*XX + YY) - 28 * (SX * (SY * (YY + XX)))) * A + J1;
  end;
end;
{$endif}

function FoldForPower(V, F: Double): Double; inline;
begin
  if (Abs(V) > LargeFold) or (Abs(F) > LargeFold) then
    Result := 4 * BoxFold(V * 0.25, F * 0.25)
  else
    Result := BoxFold(V, F);
end;

procedure HybridFolding(var x, y, z, w: Double; PIteration3D: TPIteration3D);
var
  F: Double;
  PowerStep: ThybridIteration;
begin
  F := OptionD(PIteration3D^.PVar, 24);
  // Option type 8 stores four doubles and then a native callback pointer.
  PowerStep := TPhybridIteration(PByte(PIteration3D^.PVar) - 48 - SizeOf(PowerStep))^;
  if not Assigned(PowerStep) then
    raise Exception.Create('Missing built-in power for Folding Int Pow');
  x := FoldForPower(x, F);
  y := FoldForPower(y, F);
  z := FoldForPower(z, F);
  PowerStep(x, y, z, w, PIteration3D);
end;

// Options are in descending order, immediately before the common 0.5.
type
  PAexionOptions = ^TAexionOptions;
  TAexionOptions = packed record
    Mode, PowerByDistance: Integer;
    CZMultiplier, CPower: Double;
    ConditionalPhi, RotateC: Integer;
    ZMultiplier, BulbPower: Double;
  end;

procedure AexionC(var x, y, z, w: Double; PIteration3D: TPIteration3D);
var
  Opt: PAexionOptions;
  DX, DY, DZ, P, Radius, Theta, Phi, ST, CT, SP, CP, T, SignAxis: Double;
begin
  with PIteration3D^ do
  begin
    Opt := PAexionOptions(PByte(PVar) - SizeOf(Double) - SizeOf(TAexionOptions));
    P := Opt^.BulbPower;
    Radius := Power(x*x + z*z + y*y, P * 0.5);
    SinCosD(P * ArcTan2(Sqrt(x*x + z*z), y), ST, CT);
    SinCosD(P * ArcTan2(z, x), SP, CP);
    x := CT * CP * Radius + J1;
    y := CT * SP * Radius + J2;
    z := ST * Radius * Opt^.ZMultiplier + J3;
    if Opt^.RotateC = 0 then Exit;

    P := Opt^.CPower;
    DX := x - J1;
    DY := y - J2;
    DZ := z - J3;
    if Opt^.PowerByDistance <> 0 then P := P * Sqrt(DX*DX + DY*DY + DZ*DZ);
    Radius := Sqrt(J1*J1 + J2*J2 + J3*J3);
    if (Opt^.Mode and 16) = 0 then
    begin
      DX := J1;
      DY := J2;
      DZ := J3;
    end;
    if (Opt^.Mode and 8) <> 0 then
    begin
      T := DY;
      DY := DZ;
      DZ := T;
    end;
    T := Sqrt(DX*DX + DZ*DZ);
    if (Opt^.Mode and 1) = 0 then Theta := ArcTan2(T, DY)
    else Theta := ArcTan2(DY, T);
    SignAxis := x;
    if (Opt^.Mode and 2) = 0 then Phi := ArcTan2(DZ, DX)
    else
    begin
      Phi := ArcTan2(DX, DZ);
      if (Opt^.Mode and 8) = 0 then SignAxis := z else SignAxis := y;
    end;
    if (Opt^.Mode and 4) <> 0 then
    begin
      T := Phi;
      Phi := Theta;
      Theta := T;
      if (Opt^.Mode and 8) = 0 then SignAxis := y else SignAxis := z;
    end;
    if (Opt^.ConditionalPhi <> 0) and (SignAxis >= 0) then Phi := -Phi;
    SinCosD(P * Theta, ST, CT);
    SinCosD(P * Phi, SP, CP);
    J1 := CT * CP * Radius;
    J2 := CT * SP * Radius;
    J3 := ST * Radius * Opt^.CZMultiplier;
  end;
end;

// Legacy CPU selection can still take the address of an SSE2 entry point.
procedure doHybridSSE2(PIteration3D: TPIteration3D);
begin
  doHybridPas(PIteration3D);
end;

function doHybridDESSE2(PIteration3D: TPIteration3D): Double;
begin
  Result := doHybridPasDE(PIteration3D);
end;

procedure doHybrid4DSSE2(PIteration3D: TPIteration3D);
begin
  doHybrid4DPas(PIteration3D);
end;

procedure doInterpolHybridSSE2(PIteration3D: TPIteration3D);
begin
  doInterpolHybridPas(PIteration3D);
end;

function doInterpolHybridDESSE2(PIteration3D: TPIteration3D): Double;
begin
  Result := doInterpolHybridPasDE(PIteration3D);
end;

procedure HybridCubeSSE2(var x, y, z, w: Double; PIteration3D: TPIteration3D);
begin
  HybridCube(x, y, z, w, PIteration3D);
end;

procedure HybridCubeSSE2DE(var x, y, z, w: Double; PIteration3D: TPIteration3D);
begin
  HybridCubeDE(x, y, z, w, PIteration3D);
end;

procedure HybridQuatSSE2(var x, y, z, w: Double; PIteration3D: TPIteration3D);
begin
  HybridQuat(x, y, z, w, PIteration3D);
end;

procedure HybridItIntPow2SSE2(var x, y, z, w: Double; PIteration3D: TPIteration3D);
begin
  HybridItIntPow2(x, y, z, w, PIteration3D);
end;

// The original driver branches on carry, including unordered operands.
// FPC 3.2.2 can fold "not (A >= B)" into an ordered less-than instead.
{$if defined(CPUX86_64) and defined(WIN64) and not defined(MB3D_PORTABLE_DIFS)}
function DIFSBelow(A, B: Double): Boolean; assembler; nostackframe;
asm
  ucomisd xmm0,xmm1
  setb al
end;
{$else}
function DIFSBelow(A, B: Double): Boolean; inline;
begin
  Result := IsNaN(A) or IsNaN(B) or (A < B);
end;
{$endif}

// Keep loop locals outside the caller's try/finally for FPC register allocation.
procedure HybridIFSLoop(PIteration3D: TPIteration3D; InitVectors: Boolean);
var
  n, Remaining, LastWrap, InsideBits: Integer;
  Distance: Double;
  Step: ThybridIteration2;
begin
  with ExtIteration(PIteration3D)^ do
  begin
    n := iStartFrom;
    Remaining := nHybrid[n] and $7FFFFFFF;
    LastWrap := -1;
    while True do
    begin
      while Remaining = 0 do
      begin
        Inc(n);
        if n > EndTo then
        begin
          if LastWrap = ItResultI then
            raise Exception.Create('No counted shape in dIFS repeat range');
          LastWrap := ItResultI;
          n := iRepeatFrom;
        end;
        Remaining := nHybrid[n] and $7FFFFFFF;
      end;
      // Check and call the same pointer. Reload the slot on each repeat
      // because the callback has access to the entire iteration record.
      Step := fHybrid[n];
      if not Assigned(Step) then
        raise Exception.Create('Missing dIFS callback');
      // The i386 driver passes the slot variable base in EDI.
      PVar := fHPVar[n];
      Step(x, y, z, w, PIteration3D);
      Dec(Remaining);
      if nHybrid[n] < 0 then Continue;

      Inc(ItResultI);
      Distance := Rout / VaryScale;
      if DIFSBelow(Distance, OTrap) then
      begin
        bTmp := ItResultI;
        OTrap := Distance;
        Dfree2 := Dfree1;
        // The initializing entry skips on sign, the other on nonzero.
        InsideBits := PInteger(@SmoothItD)^;
        if ((InsideBits = 0) or (InitVectors and (InsideBits > 0))) and
           DIFSBelow(Distance, RStopD) then Break;
      end;
      if ItResultI >= maxIt then Break;
    end;
  end;
end;

function RunHybridIFS3D(PIteration3D: TPIteration3D; InitVectors: Boolean): Double;
var
  SavedPVar: Pointer;
begin
  with ExtIteration(PIteration3D)^ do
  begin
    if (EndTo > High(nHybrid)) or (iStartFrom > EndTo) or (iRepeatFrom > EndTo) then
      raise Exception.Create('Invalid dIFS slot range');
    if InitVectors then
    begin
      mCopyVec(@x, @C1);
      if DoJulia then mCopyVec(@J1, @Ju1) else mCopyVec(@J1, @C1);
    end
    else bTmp := 0;
    bFirstIt := 0;
    ItResultI := 0;
    PInteger(@SmoothItD)^ := PInteger(@bIsInsideRender)^;
    VaryScale := 1;
    OTrap := d65535;
    Dfree1 := 0;
    // On no improvement both entries keep Dfree2 and the first keeps bTmp.
    SavedPVar := PVar;
    try
      HybridIFSLoop(PIteration3D, InitVectors);
    finally
      PVar := SavedPVar;
    end;
    SmoothItD := bTmp;
    ItResultI := bTmp;
    Result := OTrap;
    OTrap := Dfree2;
  end;
end;

function doHybridIFS3D(PIteration3D: TPIteration3D): Double;
begin
  Result := RunHybridIFS3D(PIteration3D, True);
end;

function doHybridIFS3DnoVecIni(PIteration3D: TPIteration3D): Double;
begin
  Result := RunHybridIFS3D(PIteration3D, False);
end;

// Experimental i386 callbacks still require the original register layout.
procedure HybridCustomIFS;
begin
  raise Exception.Create('Custom dIFS requires the i386 formula engine');
end;

procedure TestHybrid(var x, y, z, w: Double; PIteration3D: TPIteration3D);
begin
  raise Exception.Create('Test hybrid requires the i386 formula engine');
end;
