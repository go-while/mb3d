// Optional two-stage formulas. Inv selects the order of the two powers.
// In each stage U = x*x, V = y*y, T = z*z and H = U+V. Stack comments
// start with ST(0). Keep the intermediate point on the x87 stack. The
// worker uses 53-bit arithmetic but a wider exponent range than Double.
// Only the explicit spills that are read back affect the result.
const
  PolarCos = 0;
  PolarSin = 1;
  PolarRev = 2;
  PolarAzi = 3;

{$push}
{$asmmode intel}
procedure PolarFourthThenSquare(var x, y, z: Double; It: TPIteration3D;
  Fourth, Quadratic: Integer);
var
  SavedCW, TargetCW: Word;
  SavedY, H2, Diff: Double;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rcx,x; mov rdx,y; mov r8,z; mov rax,It
    mov r10,[rax+TIteration3D.PVar]
    mov r11d,Fourth; mov r9d,Quadratic
    fld qword ptr [rcx]; fmul st(0),st(0)
    fld qword ptr [rdx]; fmul st(0),st(0)
    fld qword ptr [r8]; fmul st(0),st(0)
    fld st(2); fadd st(0),st(2)                        // H T V U
    cmp r11d,PolarRev; je @RevScale
    fld st(0); fsqrt
    cmp r11d,PolarSin; je @SinScale

    // Cos factor = (T-H)/(sqrt(H)*H) * (4*z).
    fld st(2); fsub st(0),st(2); fxch st(1); fmul st(0),st(2); fdivp
    fld qword ptr [r8]; fmul qword ptr [r10+8]; fmulp
    fld st(0)                                          // duplicate for common layout
    jmp @Horizontal
  @SinScale:
    // Sin factor = 1 + (-6*H*T + T*T)/(H*H).
    fld1; fld st(2); fmul qword ptr [r10]; fmul st(0),st(4)
    fld st(4); fmul st(0),st(5); faddp
    fld st(3); fmul st(0),st(4); fdivp; faddp
    jmp @Horizontal
  @RevScale:
    // Rev applies (H+T)^2/H^2 to Y only.
    fld st(0); fmul st(0),st(1)
    fld st(1); fadd st(0),st(3); fmul st(0),st(0); fdiv st(0),st(1)
  @Horizontal:                                         // F auxiliary H T V U
    // Y = 4*F*x*(U-V)*y, P = (-6*U*V + U*U) + V*V.
    fld st(0); fmul qword ptr [r10+8]; fmul qword ptr [rcx]
    fld st(6); fsub st(0),st(6); fmulp; fmul qword ptr [rdx]
    fld st(6); fmul qword ptr [r10]; fmul st(0),st(6)
    fxch st(7); fmul st(0),st(0); faddp st(7),st(0)
    fxch st(5); fmul st(0),st(0); faddp st(6),st(0)    // F auxiliary H T Y P
    cmp r11d,PolarRev; je @RevFourth
    fmulp st(5),st(0)
    cmp r11d,PolarSin; je @SinFourth
    fstp st(0)                                         // H T Y X
    fld st(1); fmul qword ptr [r10]; fmul st(0),st(1)
    fxch st(2); fmul st(0),st(0); faddp st(2),st(0)
    fmul st(0),st(0); faddp
    jmp @Square
  @SinFourth:                                          // sqrt(H) H T Y X
    fmul qword ptr [r10+8]; fxch st(1); fsubrp st(2),st(0)
    fmulp; fmul qword ptr [r8]
    jmp @Square
  @RevFourth:                                          // F H^2 H T Y P
    fstp st(0); fld qword ptr [r10]; fxch st(4)
    fld st(5); fdiv st(0),st(2); fmul qword ptr [r10+8]
    fld st(3); fsub st(0),st(5); fmulp; fmul qword ptr [r8]
    fxch st(3); fmulp st(5),st(0); fxch st(4); fmul st(0),st(3)
    fxch st(3); fmul st(0),st(0); faddp st(3),st(0)
    fdivp st(2),st(0); fxch st(1); fld1; faddp; fmulp st(3),st(0)
    cmp r9d,PolarSin; jne @Square
    // RevSin alone reloads the intermediate Y from a Double.
    fxch st(1); fstp SavedY; fld SavedY; fxch st(1)
  @Square:                                             // Z Y X
    cmp r9d,PolarAzi; je @AziSquare
    fld st(2); fmul st(0),st(3); fld st(2); fmul st(0),st(3)
    fld st(1); fadd st(0),st(1); fld st(0); fsqrt     // sqrt(H) H V U Z Y X
    cmp r9d,PolarSin; je @SinSquare
    fdivr st(0),st(4); fadd st(0),st(0)                // 2*z/sqrt(H)
    jmp @SquareXY
  @SinSquare:
    fld st(4); fmul st(0),st(5); fdivrp st(2),st(0)
    fxch st(1); fld1; fsubrp                           // 1-T/H
  @SquareXY:
    fxch st(3); fsubrp st(2),st(0); fxch st(1); fmul st(0),st(2)
    fadd qword ptr [rax+TIteration3D.J1]; fstp qword ptr [rcx]
    fxch st(1); fmulp st(4),st(0); fxch st(2); fmulp st(3),st(0)
    fxch st(2); fadd st(0),st(0)
    fadd qword ptr [rax+TIteration3D.J2]; fstp qword ptr [rdx]
    cmp r9d,PolarSin; je @SinZ
    fxch st(1); fmul st(0),st(0); fsubrp
    jmp @StoreZ
  @SinZ:
    fmulp; fadd st(0),st(0)
    jmp @StoreZ
  @AziSquare:
    fld st(2); fmul st(0),st(3); fxch st(1)
    fld st(2); fmul st(0),st(3); fld st(1); fmul st(0),st(2)
    fld st(3); fadd st(0),st(2); fmul st(0),st(0); fstp H2
    fld1; fld st(4); fsub st(0),st(3); fstp Diff       // 1 T V Z U Y X
    fld st(6); fmul qword ptr [r10+24]; fmulp st(6),st(0)
    fld Diff; fmul qword ptr [r10+24]; fmul st(0),st(2); fdiv H2
    fsubp; fmulp st(5),st(0); fxch st(4)
    fld qword ptr [r10+24]; fchs; fmulp st(6),st(0)
    fxch st(2); fmulp st(5),st(0); fxch st(4)
    fld st(2); fmul st(0),st(3); fxch st(3)
    fmul qword ptr [r10+16]; fmul st(0),st(5); fsubp st(3),st(0)
    fxch st(4); fmul st(0),st(0); faddp st(2),st(0)
    fxch st(2); fmulp; fdiv H2; fsubr Diff
    fadd qword ptr [rax+TIteration3D.J1]; fstp qword ptr [rcx]
    fadd qword ptr [rax+TIteration3D.J2]; fstp qword ptr [rdx]
  @StoreZ:
    fadd qword ptr [rax+TIteration3D.J3]; fstp qword ptr [r8]
    fnclex; fldcw SavedCW
  end ['rcx','rdx','r8','rax','r10','r11','r9'];
end;

procedure PolarSquareThenFourth(var x, y, z: Double; It: TPIteration3D;
  Quadratic, Fourth: Integer);
var
  SavedCW, TargetCW: Word;
  SavedV, SavedH, SavedT, SavedZ, H2: Double;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rcx,x; mov rdx,y; mov r8,z; mov rax,It
    mov r10,[rax+TIteration3D.PVar]
    mov r9d,Quadratic; mov r11d,Fourth
    fld qword ptr [rcx]; fmul st(0),st(0)
    fld qword ptr [rdx]; fmul st(0),st(0)
    cmp r9d,PolarAzi; je @AziSquare
    fld st(1); fadd st(0),st(1); fld st(0); fsqrt
    cmp r9d,PolarSin; je @SinSquare

    // Cos square uses 2*z/sqrt(H) for X and Y, and T-H for Z.
    fdivr qword ptr [r8]; fadd st(0),st(0)
    fld st(0); fmul qword ptr [rcx]; fmul qword ptr [rdx]; fadd st(0),st(0)
    fxch st(3); fsubp st(4),st(0); fmulp st(3),st(0); fxch st(2)
    fld qword ptr [r8]; fmul st(0),st(0); fsubrp st(3),st(0); fxch st(2)
    jmp @QuarticStage
  @SinSquare:
    // Sin square uses 1-T/H for X and Y, and 2*sqrt(H)*z for Z.
    fld1; fld qword ptr [r8]; fmul st(0),st(0)
    fdivrp st(3),st(0); fsubrp st(2),st(0)
    fld st(1); fmul qword ptr [rcx]; fmul qword ptr [rdx]; fadd st(0),st(0)
    fxch st(4); fsubrp st(3),st(0); fxch st(2); fmulp
    fxch st(1); fmul qword ptr [r8]; fadd st(0),st(0)    // Z X Y
    fxch st(1)
    jmp @Reorder
  @AziSquare:
    // D=U-V, P=U*U-6*U*V+V*V. This order keeps D and H^2 in
    // registers for both D-T*P/H^2 and 2*x*y*(1-2*D*T/H^2).
    fld qword ptr [r8]; fmul st(0),st(0)
    fld st(2); fadd st(0),st(2); fmul st(0),st(0)
    fld1; fld st(4); fsub st(0),st(4)
    fld qword ptr [rcx]; fmul qword ptr [r10+24]; fmul qword ptr [rdx]
    fld st(1); fmul qword ptr [r10+24]; fmul st(0),st(5); fdiv st(0),st(4)
    fsubp st(3),st(0); fmulp st(2),st(0); fxch st(1)
    fld qword ptr [r10+24]; fchs; fmul qword ptr [rcx]; fmul qword ptr [r8]
    fld st(6); fmul st(0),st(7); fxch st(7)
    fmul qword ptr [r10+16]; fmul st(0),st(6); fsubp st(7),st(0)
    fxch st(5); fmul st(0),st(0); faddp st(6),st(0); fxch st(5)
    fmulp st(3),st(0); fxch st(2); fdivrp; fsubp
  @Reorder:                                             // X Z Y
    cmp r11d,PolarCos; je @CosFourth
    fxch st(2); fxch st(1)
  @QuarticStage:                                        // Z Y X
    fld st(2); fmul st(0),st(3); fld st(2); fmul st(0),st(3)
    cmp r11d,PolarRev; je @RevFourth
    // Sin fourth. Only the denominator and final Z use the saved
    // Doubles. The numerator still uses H and T with their full range.
    fld st(2); fst SavedZ; fmulp st(3),st(0)
    fld st(1); fadd st(0),st(1); fld st(0); fsqrt
    fld1; fxch st(2); fst SavedH
    fmul qword ptr [r10]; fmul st(0),st(5); fxch st(5); fst SavedT
    fmul st(0),st(0); faddp st(5),st(0)
    fld SavedH; fmul st(0),st(0); fdivp st(5),st(0)
    fxch st(1); faddp st(4),st(0)                       // sqrt(H) V U F Y X
    fld st(3); fmul qword ptr [r10+8]; fmulp st(6),st(0)
    fld st(2); fsub st(0),st(2); fmulp st(6),st(0)
    fxch st(4); fmulp st(5),st(0); fxch st(4)
    fld st(1); fmul qword ptr [r10]; fmul st(0),st(5)
    fxch st(2); fmul st(0),st(0); faddp st(2),st(0)
    fxch st(4); fmul st(0),st(0); faddp; fmulp
    fxch st(1); fmul qword ptr [r10+8]
    fld SavedH; fsub SavedT; fmulp; fmul SavedZ; fxch st(1)
    jmp @StoreXZY
  @RevFourth:                                           // V U Z Y X
    fld st(2); fmul st(0),st(3)
    fld st(2); fadd st(0),st(2)
    fld st(0); fmul st(0),st(1); fstp H2               // H T V U Z Y X
    fld st(0); fadd st(0),st(2); fmul st(0),st(0); fdiv H2
    fmul qword ptr [r10+8]; fmulp st(7),st(0)
    fld st(3); fsub st(0),st(3); fmulp st(7),st(0)
    fxch st(5); fmulp st(6),st(0); fxch st(5)
    fld qword ptr [r10]; fld st(3); fmul st(0),st(1); fmul st(0),st(3)
    fxch st(4); fmul st(0),st(0); faddp st(4),st(0)
    fxch st(2); fmul st(0),st(0); faddp st(3),st(0); fxch st(2)
    fld H2; fdivr st(0),st(1); fmul qword ptr [r10+8]
    fld st(5); fsub st(0),st(7); fmulp; fmulp st(4),st(0)
    fxch st(4); fmulp; fmul st(0),st(4); fxch st(4)
    fmul st(0),st(0); faddp st(4),st(0); fxch st(3)
    fdiv H2; fld1; faddp; fmulp st(2),st(0); fxch st(1)
  @StoreXZY:
    fadd qword ptr [rax+TIteration3D.J1]; fstp qword ptr [rcx]
    fxch st(1)
    jmp @StoreYZ
  @CosFourth:                                           // X Z Y
    fld st(0); fmul st(0),st(1); fld st(3); fmul st(0),st(4)
    fld st(3); fmul st(0),st(4)
    fld st(2); fxch st(2); fst SavedV; faddp st(2),st(0)
    fld st(1); fsqrt; fld st(1); fsub st(0),st(3)
    fxch st(1); fmul st(0),st(3); fdivp
    fxch st(5); fmul qword ptr [r10+8]; fmulp st(5),st(0)
    fld st(4); fmul qword ptr [r10+8]; fmulp st(4),st(0)
    fld st(2); fld SavedV; fsub st(1),st(0)
    fxch st(5); fmulp; fmulp st(6),st(0); fxch st(5)
    fld st(2); fmul qword ptr [r10]; fmul st(0),st(4)
    fxch st(3); fmul st(0),st(0); faddp st(3),st(0)
    fxch st(3); fmul st(0),st(0); faddp st(2),st(0)
    fxch st(1); fmulp st(3),st(0); fxch st(2)
    fld st(3); fmul qword ptr [r10]; fmul st(0),st(3)
    fxch st(4); fmul st(0),st(0); faddp st(4),st(0)
    fxch st(2); fmul st(0),st(0); faddp st(3),st(0); fxch st(1)
    fadd qword ptr [rax+TIteration3D.J1]; fstp qword ptr [rcx]
  @StoreYZ:
    fadd qword ptr [rax+TIteration3D.J2]; fstp qword ptr [rdx]
    fadd qword ptr [rax+TIteration3D.J3]; fstp qword ptr [r8]
    fnclex; fldcw SavedCW
  end ['rcx','rdx','r8','rax','r10','r11','r9'];
end;
{$pop}

procedure NativeCosAziTwoStage(var x, y, z, w: Double; It: TPIteration3D);
begin
  PolarFourthThenSquare(x, y, z, It, PolarCos, PolarAzi);
end;

procedure NativeCosAziTwoStageInv(var x, y, z, w: Double; It: TPIteration3D);
begin
  PolarSquareThenFourth(x, y, z, It, PolarAzi, PolarCos);
end;

procedure NativeCosSinTwoStage(var x, y, z, w: Double; It: TPIteration3D);
begin
  PolarFourthThenSquare(x, y, z, It, PolarCos, PolarSin);
end;

// CosSinTwoStageInv and SinCosTwoStageInv use the square named first.
procedure NativeCosSinTwoStageInv(var x, y, z, w: Double; It: TPIteration3D);
begin
  PolarSquareThenFourth(x, y, z, It, PolarCos, PolarSin);
end;

procedure NativeRevCosTwoStage(var x, y, z, w: Double; It: TPIteration3D);
begin
  PolarFourthThenSquare(x, y, z, It, PolarRev, PolarCos);
end;

procedure NativeRevCosTwoStageInv(var x, y, z, w: Double; It: TPIteration3D);
begin
  PolarSquareThenFourth(x, y, z, It, PolarCos, PolarRev);
end;

procedure NativeRevSinTwoStage(var x, y, z, w: Double; It: TPIteration3D);
begin
  PolarFourthThenSquare(x, y, z, It, PolarRev, PolarSin);
end;

procedure NativeRevSinTwoStageInv(var x, y, z, w: Double; It: TPIteration3D);
begin
  PolarSquareThenFourth(x, y, z, It, PolarSin, PolarRev);
end;

procedure NativeSinAziTwoStageInv(var x, y, z, w: Double; It: TPIteration3D);
begin
  PolarSquareThenFourth(x, y, z, It, PolarAzi, PolarSin);
end;

procedure NativeSinCosTwoStage(var x, y, z, w: Double; It: TPIteration3D);
begin
  PolarFourthThenSquare(x, y, z, It, PolarSin, PolarCos);
end;

procedure NativeSinCosTwoStageInv(var x, y, z, w: Double; It: TPIteration3D);
begin
  PolarSquareThenFourth(x, y, z, It, PolarSin, PolarCos);
end;
