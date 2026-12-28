// These orbits depend on the x87 exponent range between saved coordinates.
// RCX, RDX and R8 address X, Y and Z. RAX is the iteration and R10 its options.
{$push}
{$asmmode intel}

// Fold XY, optionally YZ, then XZ. Each plane has its own five sign bits.
procedure NativeBuddhiRotX3b(var x, y, z, w: Double; It: TPIteration3D);
var
  SavedCW, TargetCW: Word;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rax,It; mov r10,[rax+TIteration3D.PVar]
    mov rcx,x; mov rdx,y; mov r8,z
    fld qword ptr [rcx]; fld qword ptr [rdx]; fld st(1); fld st(1)
    fmul st(0),st(2); fxch st(1); fmul st(0),st(3); faddp st(1),st(0)
    mov r11d,[r10-12]; fsqrt; fld st(2); fxch st(1); fld1; fdivrp st(1),st(0)
    test r11b,8; fld st(2); jz @AbsY1
    fxch st(2); fabs; fxch st(2)
  @AbsY1:
    test r11b,16; jz @SquareXY
    fstp st(0); fld st(2); fabs
  @SquareXY:
    fld st(4); fxch st(1); fmul st(0),st(4); fxch st(1)
    test r11b,4; fmulp st(3),st(0); fsubp st(2),st(0); jz @SignX1
    fxch st(1); fabs; fxch st(1)
  @SignX1:
    test r11b,1; jz @SignY1
    fxch st(3); fabs; fxch st(3)
  @SignY1:
    test r11b,2; jz @FinishXY
    fxch st(2); fabs; fxch st(2)
  @FinishXY:
    fmul st(1),st(0); fxch st(3); fmulp st(2),st(0)
    test dword ptr [r10-24],1; fstp qword ptr [rcx]; fadd st(0),st(0)
    fmulp st(1),st(0); fst qword ptr [rdx]; jnz @SkipYZ
    fld qword ptr [r8]; fld st(1)
    mov r11d,[r10-16]; fld st(1); fxch st(1); fmul st(0),st(3); fxch st(1)
    fmul st(0),st(2); faddp st(1),st(0); fld st(2); fxch st(1); fsqrt; fld1
    fdivrp st(1),st(0)
    test r11b,8; fld st(2); jnz @AbsY2
  @AbsZ2:
    test r11b,16; jz @SquareYZ
    fstp st(0); fld st(2); fabs
  @SquareYZ:
    fld st(4); fxch st(1); fmul st(0),st(4); fxch st(1)
    test r11b,4; fmulp st(3),st(0); fsubp st(2),st(0); jz @SignY2
    fxch st(1); fabs; fxch st(1)
  @SignY2:
    test r11b,1; jz @SignZ2
    fxch st(3); fabs; fxch st(3)
  @SignZ2:
    test r11b,2; jz @FinishYZ
    fxch st(2); fabs; fxch st(2)
  @FinishYZ:
    fxch st(3); fmulp st(2),st(0); fmul st(0),st(2); fxch st(1); fadd st(0),st(0)
    fstp qword ptr [r8]; fstp qword ptr [rdx]; fmul qword ptr [r8]
    fstp qword ptr [r8]; jmp @StartXZ
  @SkipYZ:
    fstp st(0)
  @StartXZ:
    fld qword ptr [rcx]; fld qword ptr [r8]
    mov r11d,[r10-20]; fld st(1); fld st(1); fmul st(0),st(2); fxch st(1)
    fmul st(0),st(3); faddp st(1),st(0); fld st(2); fxch st(1); fsqrt; fld1
    fdivrp st(1),st(0)
    test r11b,8; fld st(2); jz @AbsZ3
    fxch st(2); fabs; fxch st(2)
  @AbsZ3:
    test r11b,16; jz @SquareXZ
    fstp st(0); fld st(2); fabs
  @SquareXZ:
    fld st(4); fxch st(1); fmul st(0),st(4); fxch st(1)
    test r11b,4; fmulp st(3),st(0); fsubp st(2),st(0); jz @SignX3
    fxch st(1); fabs; fxch st(1)
  @SignX3:
    test r11b,1; jz @SignZ3
    fxch st(3); fabs; fxch st(3)
  @SignZ3:
    test r11b,2; jz @FinishXZ
    fxch st(2); fabs; fxch st(2)
  @FinishXZ:
    fxch st(3); fmulp st(2),st(0); test dword ptr [r10-24],2; fmul st(0),st(2)
    fxch st(1); fadd st(0),st(0); fmulp st(2),st(0); jz @ScaleByRadius
    fld qword ptr [rdx]; fld st(1); fld st(1); fxch st(1); fmul st(0),st(3)
    fxch st(1); fmul st(0),st(2); faddp st(1),st(0); fld st(3); fmul st(0),st(4)
    faddp st(1),st(0)
  @AddJulia:
    fmul st(2),st(0); fmul st(1),st(0); fmulp st(3),st(0); fxch st(1)
    fadd qword ptr [rax+TIteration3D.J1]; fxch st(1)
    fadd qword ptr [rax+TIteration3D.J2]; fxch st(2)
    fadd qword ptr [rax+TIteration3D.J3]; fxch st(1); fstp qword ptr [rcx]
    fxch st(1); fstp qword ptr [rdx]; fstp qword ptr [r8]
    jmp @RestoreOrbitCW
  @ScaleByRadius:
    fld qword ptr [rdx]; fld st(1); fld st(1); fxch st(1); fmul st(0),st(3)
    fxch st(1); fmul st(0),st(2); faddp st(1),st(0); fld st(3); fmul st(0),st(4)
    faddp st(1),st(0); fsqrt; jmp @AddJulia
  @AbsY2:
    fxch st(2); fabs; fxch st(2); jmp @AbsZ2
  @RestoreOrbitCW:
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r8','r10','r11'];
end;

// The three toggles select normalization, squaring and a reciprocal.
procedure NativeMandelCup(var x, y, z, w: Double; It: TPIteration3D);
var
  SavedCW, TargetCW: Word;
  Scale: Double;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rax,It; mov r10,[rax+TIteration3D.PVar]
    mov rcx,x; mov rdx,y; mov r8,z
    fld qword ptr [rcx]; fld qword ptr [rdx]; fld qword ptr [r10-28]; fld st(2)
    fld qword ptr [r8]; fxch st(2); fstp Scale; fld st(2); fxch st(1)
    fmul st(0),st(4); fxch st(1); fmul st(0),st(3); fld qword ptr [r10-36]
    fxch st(2); faddp st(1),st(0); fld st(2)
    mov r11d,[r10-12]; fmul st(0),st(3)
    test r11d,r11d; faddp st(1),st(0); fsqrt; jz @PlainScale
    fld1; fld st(0); fdiv st(0),st(2); fmul st(6),st(0); fmulp st(5),st(0)
  @CupScale:
    fld st(0)
    mov r11d,[r10-16]; fdiv st(0),st(2)
    test r11d,r11d; fmulp st(4),st(0); fxch st(3); fadd st(0),st(2)
    jz @SelectInverse
    fmul st(0),st(0); fxch st(2); fmul st(0),st(0); fxch st(2)
  @SelectInverse:
    mov r11d,[r10-20]; fld st(0)
    test r11d,r11d; jnz @Direct
    fstp st(0); fld1; fdivrp st(1),st(0); jmp @Project
  @Direct:
    fstp st(1)
  @Project:
    fmul st(5),st(0); fmulp st(4),st(0); fld st(4); fld st(4); fmul st(0),st(5)
    fxch st(1); fmul st(0),st(6); fxch st(5); fmulp st(6),st(0); fsubp st(4),st(0)
    fxch st(4); fadd st(0),st(0); fld st(1); fld st(1); fld st(5); fxch st(2)
    fmulp st(4),st(0); fmul st(0),st(2); fxch st(1); fmul st(0),st(5); fxch st(3)
    fadd st(0),st(4); fxch st(3); faddp st(1),st(0); fxch st(2); fmul Scale
    fld st(2); fsub st(0),st(4); fxch st(3); faddp st(4),st(0); fxch st(3); fld1
    fdivrp st(1),st(0); fmul st(3),st(0); fmulp st(2),st(0); fld st(4); fxch st(1)
    fmul st(0),st(3); fxch st(1); fmulp st(5),st(0); fxch st(2); fmulp st(3),st(0)
    fxch st(2); fmul st(0),st(3); fxch st(1); fmul st(0),st(3); fxch st(2)
    fmulp st(3),st(0); fadd qword ptr [rax+TIteration3D.J1]; fxch st(1)
    fadd qword ptr [rax+TIteration3D.J2]; fxch st(2)
    fadd qword ptr [rax+TIteration3D.J3]; fxch st(1); fstp qword ptr [rcx]
    fxch st(1); fstp qword ptr [rdx]; fstp qword ptr [r8]
    jmp @RestoreOrbitCW
  @PlainScale:
    fld1; jmp @CupScale
  @RestoreOrbitCW:
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r8','r10','r11'];
end;

procedure NativeYPicartP8(var x, y, z, w: Double; It: TPIteration3D);
var
  U, V, H: Double;
  Radial: packed array[0..9] of Byte;
  SavedCW, TargetCW: Word;

  function Component(Value, J: Double; PowerBuf: Pointer): Double;
  var
    T: array[1..8] of Double;
    I: Integer;
    Numerator, Denominator, R: Double;
  begin
    T[1] := Value;
    for I := 2 to 8 do T[I] := T[I - 1] * Value;
    Numerator := ((-7 * T[3] + T[1]) + 7 * T[5]) - T[7];
    Denominator := 1 + Abs(((-28 * T[6] + T[8]) + 70 * T[4]) - 28 * T[2]);
    // The eighth power is retained in the x87 stack for all three axes.
    asm
      mov rax,PowerBuf; fld tbyte ptr [rax]
      fadd st(0),st(0); fadd st(0),st(0); fadd st(0),st(0)
      fmul Numerator; fdiv Denominator
      fadd J; fstp R
    end ['rax'];
    Result := R;
  end;

begin
  U := x;
  V := y;
  H := z;
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    fld U; fmul st(0),st(0)
    fld V; fmul st(0),st(0); faddp
    fld H; fmul st(0),st(0); faddp
    fsqrt; fld1; fdiv st(0),st(1)
    fld st(0); fmul U; fstp U
    fld st(0); fmul V; fstp V
    fmul H; fstp H
    fmul st(0),st(0); fmul st(0),st(0); fmul st(0),st(0)
    lea rax,Radial; fstp tbyte ptr [rax]
  end ['rax'];
  x := Component(U, It^.J1, @Radial);
  y := Component(V, It^.J2, @Radial);
  z := Component(H, It^.J3, @Radial);
  asm fnclex; fldcw SavedCW end;
end;
{$pop}
