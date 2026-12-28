type
  TStockPineKind = (pkPine, pkPinegon, pkPinehedron);

{$push}
{$asmmode intel}
procedure StockPinePolygon(var y, z: Double; P: Pointer);
var
  HalfSector, Period: Double;
  InvalidStep: Integer;
  SavedCW, TargetCW: Word;
begin
  InvalidStep := 0;
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rcx,y; mov rdx,z; mov r10,P
    fld qword ptr [r10+24]; fdiv qword ptr [r10-84]; fst HalfSector
    fadd st(0),st(0); fstp Period
    // Keep FPATAN's extra bits until the first subtraction or FCOS.
    fld qword ptr [rdx]; fld qword ptr [rcx]; fpatan; fabs
    fcom HalfSector; fnstsw ax; test ah,$41; jnz @Cosine
    fld Period; ftst; fnstsw ax; fstp st(0); test ah,$41; jnz @BadStep
    mov r11d,32
  @Reduce:
    fsub Period
    fcom HalfSector; fnstsw ax; test ah,$41; jnz @Cosine
    dec r11d; jnz @Reduce
    // Stop before repeated subtractions can stall on a very small step.
    fld st(0); fdiv Period; frndint; fmul Period; fsubp st(1),st(0)
  @Cosine:
    fcos; fld st(0)
    fmul qword ptr [rcx]; fstp qword ptr [rcx]
    fmul qword ptr [rdx]; fstp qword ptr [rdx]
    jmp @Restore
  @BadStep:
    fstp st(0); mov InvalidStep,1
  @Restore:
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r10','r11'];
  if InvalidStep <> 0 then
    raise ERangeError.Create('BT1Pinegon requires a positive sector width');
end;

// Keep Pinegon's x87 intermediates separate from Pine and Pinehedron.
procedure StockPinegonStep(var x, y, z: Double; It: TPIteration3D);
var
  P: Pointer;
  Iter: ShortInt;
  T, SineD, CosineD, XX, YY, ZZ, Factor: Double;
  SavedCW, TargetCW: Word;
begin
  P := It^.PVar;
  Iter := ShortInt(It^.ItResultI and $FF);
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rcx,x; mov rdx,y; mov r8,z; mov r10,P
    // DEC AL gives a zero low byte exactly 256 folds.
    mov al,byte ptr [r10-68]
  @Fold:
    fld qword ptr [rcx]; fmul qword ptr [r10]
    fld qword ptr [r8]; fmul qword ptr [r10+8]; fchs; faddp st(1),st(0)
    fmul qword ptr [r10+16]; fstp T
    fld qword ptr [rcx]; fmul qword ptr [r10+8]
    fld qword ptr [r8]; fmul qword ptr [r10]; faddp st(1),st(0); fabs
    fld T; fld qword ptr [rdx]; fmul qword ptr [r10+16]; fchs
    faddp st(1),st(0); fabs
    fld T; fld qword ptr [rdx]; fmul qword ptr [r10+16]
    faddp st(1),st(0); fabs
    fstp qword ptr [rdx]; fstp qword ptr [rcx]; fstp qword ptr [r8]

    fld qword ptr [rcx]; fadd qword ptr [rdx]; fmul qword ptr [r10+16]; fstp T
    fld qword ptr [rcx]; fchs; fadd qword ptr [rdx]; fmul qword ptr [r10+16]
    fld T; fmul qword ptr [r10]
    fld qword ptr [r8]; fmul qword ptr [r10+8]; faddp st(1),st(0)
    fld T; fmul qword ptr [r10+8]; fchs
    fld qword ptr [r8]; fmul qword ptr [r10]; faddp st(1),st(0)
    fstp qword ptr [r8]; fstp qword ptr [rcx]; fstp qword ptr [rdx]

    fld qword ptr [rcx]; fmul qword ptr [r10-16]; fsub qword ptr [r10-24]
    fstp qword ptr [rcx]
    fld qword ptr [rdx]; fmul qword ptr [r10-16]; fstp qword ptr [rdx]
    fld qword ptr [r8]; fmul qword ptr [r10-16]; fstp qword ptr [r8]
    dec al; jnz @Fold

    mov al,Iter; cmp al,byte ptr [r10-60]; je @Rotate
    cmp al,byte ptr [r10-64]; jl @Restore
  @Rotate:
    // C2 is unspecified for nonfinite operands. Check those separately.
    mov eax,dword ptr [r10-52]; and eax,$7FF00000
    cmp eax,$7FF00000; je @InvalidAngle
    fld qword ptr [r10-56]; fsincos; fnstsw ax; test ah,4; jz @RotateYZ
    // At |angle| >= 2^63 FSINCOS leaves only the original argument.
    fstp st(0)
  @InvalidAngle:
    fldz; fldz; fdivp st(1),st(0); fld st(0)
  @RotateYZ:
    // The Z sum uses the live sine. The Y difference uses its Double copy.
    fstp CosineD; fst SineD
    fld qword ptr [r8]; fmulp st(1),st(0)
    fld qword ptr [rdx]; fmul CosineD; faddp st(1),st(0)
    fld qword ptr [rdx]; fmul SineD
    fld qword ptr [r8]; fmul CosineD; fchs; faddp st(1),st(0)
    fstp qword ptr [rdx]; fstp qword ptr [r8]
  @Restore:
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r8','r10'];

  if (Iter = ShortInt(OptionI(P, 72) and $FF)) or
     (Iter >= ShortInt(OptionI(P, 76) and $FF)) then
    StockPinePolygon(y, z, P);

  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rcx,x; mov rdx,y; mov r8,z; mov r9,It; mov r10,P
    fld qword ptr [rcx]; fmul st(0),st(0); fstp XX
    fld qword ptr [rdx]; fmul st(0),st(0); fstp YY
    fld qword ptr [r8]; fmul st(0),st(0); fstp ZZ
    fld qword ptr [rcx]; fadd st(0),st(0)
    fld YY; fadd ZZ; fsqrt; fdivp st(1),st(0); fstp Factor
    fld XX; fsub YY; fsub ZZ
    fld Factor; fld YY; fsub ZZ; fmulp st(1),st(0)
    fld Factor; fadd st(0),st(0); fmul qword ptr [r8]; fmul qword ptr [rdx]
    // Stock interchanges the pixel multipliers for J2 and J3.
    fld qword ptr [r9+TIteration3D.J2]; fmul qword ptr [r10-48]
    faddp st(1),st(0); fstp qword ptr [rdx]
    fld qword ptr [r9+TIteration3D.J3]; fmul qword ptr [r10-40]
    faddp st(1),st(0); fstp qword ptr [r8]
    fld qword ptr [r9+TIteration3D.J1]; fmul qword ptr [r10-32]
    faddp st(1),st(0); fstp qword ptr [rcx]
    fnclex; fldcw SavedCW
  end ['rcx','rdx','r8','r9','r10'];
end;
{$pop}

procedure StockPinePolyhedron(var x, y, z: Double);
var
  U, V, YY, Factor: Double;
  Scale, YScaled, ZScaled: Extended;

  function Normalize(Ratio: Extended): Extended;
  begin
    if Ratio > 1 then Ratio := 1 / Ratio;
    Result := 1 / Sqrt(Ratio + 1);
  end;

begin
  Scale := Normalize(Sqr(Extended(y)) / Sqr(Extended(z)));
  YScaled := Scale * y;
  U := YScaled;
  YY := Sqr(YScaled);
  ZScaled := Scale * z;
  V := ZScaled;
  Factor := Normalize((Sqr(ZScaled) + YY) / Sqr(Extended(x)));
  z := Extended(V) * Factor;
  y := Extended(U) * Factor;
  x := Extended(x) * Factor;
end;

procedure StockPine(var x, y, z: Double; It: TPIteration3D; Kind: TStockPineKind);
var
  P: Pointer;
  K: PDouble;
  Count, I, Iter: Integer;
  T, XX, YY, ZZ, Factor, SN, CS: Double;
  A, B, C, Sine, Cosine: Extended;

  function IterOption(Offset: PtrUInt): Integer;
  begin
    Result := ShortInt(OptionI(P, Offset) and $FF);
  end;

begin
  if Kind = pkPinegon then
  begin
    StockPinegonStep(x, y, z, It);
    Exit;
  end;
  P := It^.PVar;
  K := PDouble(P);
  if Kind = pkPine then Count := OptionI(P, 52) and $FF
  else Count := OptionI(P, 68) and $FF;
  // DEC AL / JNZ runs the body 256 times for a zero low byte.
  if Count = 0 then Count := 256;
  for I := 1 to Count do
  begin
    T := (Extended(x) * K[0] - Extended(z) * K[1]) * K[2];
    C := Abs(Extended(x) * K[1] + Extended(z) * K[0]);
    A := Abs(T - Extended(y) * K[2]);
    y := Abs(T + Extended(y) * K[2]);
    x := A;
    z := C;
    T := (Extended(x) + y) * K[2];
    B := (-Extended(x) + y) * K[2];
    x := Extended(T) * K[0] + Extended(z) * K[1];
    z := -(Extended(T) * K[1]) + Extended(z) * K[0];
    y := B;
    x := Extended(x) * OptionD(P, 16) - OptionD(P, 24);
    y := Extended(y) * OptionD(P, 16);
    z := Extended(z) * OptionD(P, 16);
  end;
  if Kind <> pkPine then
  begin
    // The JG test uses signed low bytes. The rotation stores the
    // difference in Y and the sum in Z, even for an angle of zero.
    Iter := ShortInt(It^.ItResultI and $FF);
    if (Iter = IterOption(60)) or (Iter >= IterOption(64)) then
    begin
      Math.SinCos(Extended(OptionD(P, 56)), Sine, Cosine);
      CS := Cosine;
      SN := Sine;
      C := Sine * z + Extended(y) * CS;
      y := Extended(y) * SN - Extended(z) * CS;
      z := C;
    end;
    if Iter = IterOption(72) then
      // Pinehedron never reads PolyIterAfter, Sides or Sides2.
      StockPinePolyhedron(x, y, z);
  end;
  XX := Sqr(Extended(x));
  YY := Sqr(Extended(y));
  ZZ := Sqr(Extended(z));
  Factor := (Extended(x) + x) / Sqrt(Extended(YY) + ZZ);
  A := Extended(XX) - YY - ZZ;
  C := Factor * (Extended(YY) - ZZ);
  B := (Extended(Factor) + Factor) * z * y;
  // The pixel multipliers for J2 and J3 are interchanged.
  y := B + Extended(It^.J2) * OptionD(P, 48);
  z := C + Extended(It^.J3) * OptionD(P, 40);
  x := A + Extended(It^.J1) * OptionD(P, 32);
end;

procedure NativeBT1Pine(var x, y, z, w: Double; It: TPIteration3D);
begin
  StockPine(x, y, z, It, pkPine);
end;

procedure NativeBT1Pinegon(var x, y, z, w: Double; It: TPIteration3D);
begin
  StockPine(x, y, z, It, pkPinegon);
end;

procedure NativeBT1Pinehedron(var x, y, z, w: Double; It: TPIteration3D);
begin
  StockPine(x, y, z, It, pkPinehedron);
end;

type
  TStockTgladKind = (tkDihed, tkDihed2, tkTetra2);

{$push}
{$asmmode intel}
procedure StockTglad(var x, y, z: Double; It: TPIteration3D; Kind: TStockTgladKind);
const
  DihedCode = Ord(tkDihed);
  TetraCode = Ord(tkTetra2);
var
  MapKind: Integer;
  SavedCW, TargetCW: Word;
  Radius, ZRatio, Slope, Slope2, Norm, Mag, Inv, SinOmega, CosOmega, SinAngle: Double;
  CubeX, CubeY, Q2, RealPart, ImagPart, Mult, J, Ni, Nr: Double;
begin
  MapKind := Ord(Kind);
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rcx,x; mov rdx,y; mov r8,z
    mov rax,It; mov r10,[rax+TIteration3D.PVar]
    // Both counters run once for zero and at most seven times.
    movzx r11d,byte ptr [r10-12]; and r11d,7
  @Pass:
    // Keep XY^2 and R^2 in x87 registers through both square roots.
    // Even the square of a subnormal Double fits the x87 exponent range.
    fld qword ptr [rcx]; fmul st(0),st(0)
    fld qword ptr [rdx]; fmul st(0),st(0); faddp st(1),st(0)
    fld st(0); fld qword ptr [r8]; fmul st(0),st(0); faddp st(1),st(0)
    // Stock checks C0 alone, so unordered values continue through the map.
    fcom qword ptr [r10+48]; fnstsw ax; test ah,1; jz @BailRadius
    fsqrt; fst Radius
    fld qword ptr [r8]; fdivrp st(1),st(0); fstp ZRatio
    fsqrt; fsub qword ptr [rdx]; fdiv qword ptr [rcx]; fst Slope
    fmul st(0),st(0); fst Slope2
    fld1; faddp st(1),st(0); fld1; fdivrp st(1),st(0)
    fld1; fadd ZRatio; fld1; fsub ZRatio; fdivrp st(1),st(0); fsqrt
    fmulp st(1),st(0)
    fld st(0); fadd st(0),st(0); fmul Slope
    cmp MapKind,DihedCode; je @DihedAxes
    fstp qword ptr [rdx]
    fld1; fsubr Slope2; fmulp st(1),st(0); fstp qword ptr [rcx]
    jmp @StartMaps
  @DihedAxes:
    fstp qword ptr [rcx]
    fld1; fsub Slope2; fmulp st(1),st(0); fstp qword ptr [rdx]
  @StartMaps:
    movzx r9d,byte ptr [r10-16]; and r9d,7
  @Map:
    cmp MapKind,TetraCode; jne @DihedMap
    // Tetrahedral cubic. The imaginary component uses the live cube,
    // while the following square reloads the stored Double.
    fld qword ptr [rcx]; fld st(0); fmul st(0),st(0); fmulp st(1),st(0)
    fld qword ptr [rdx]; fmul st(0),st(0); fmul qword ptr [r10+8]
    fmul qword ptr [rcx]; faddp st(1),st(0)
    fcom qword ptr [r10+48]; fnstsw ax; test ah,1; jz @BailMap
    fstp CubeX
    fld qword ptr [rdx]; fld st(0); fmul st(0),st(0); fmulp st(1),st(0)
    fld qword ptr [rcx]; fmul st(0),st(0); fmul qword ptr [r10+8]
    fmul qword ptr [rdx]; faddp st(1),st(0); fst CubeY
    fmul qword ptr [r10+32]; fstp ImagPart
    fld CubeY; fmul st(0),st(0); fstp Q2
    fld CubeX; fadd qword ptr [r10+24]
    fld qword ptr [r10+16]; fsub CubeX; fmulp st(1),st(0); fsub Q2; fstp RealPart
    fld CubeX; fadd qword ptr [r10+24]; fmul st(0),st(0); fadd Q2
    fld qword ptr [r10+24]; fchs; fdivrp st(1),st(0); fstp Mult
    fld RealPart; fmul qword ptr [rcx]
    fld ImagPart; fmul qword ptr [rdx]; fchs; faddp st(1),st(0); fmul Mult
    fld RealPart; fmul qword ptr [rdx]
    fld ImagPart; fmul qword ptr [rcx]; faddp st(1),st(0); fmul Mult
    fstp qword ptr [rdx]; fstp qword ptr [rcx]
    jmp @SquareRadius

  @DihedMap:
    fld qword ptr [rcx]; fmul st(0),st(0)
    fld qword ptr [rdx]; fmul st(0),st(0); faddp st(1),st(0)
    fcom qword ptr [r10+48]; fnstsw ax; test ah,1; jz @BailMap
    fstp J
    // Imaginary and real numerators round separately before scaling.
    fld qword ptr [rdx]; fchs; fld J; fld1; faddp st(1),st(0); fmulp st(1),st(0)
    fld J; fld qword ptr [rcx]; fmul qword ptr [r10+40]; fsubp st(1),st(0)
    fld1; fsubp st(1),st(0); fmulp st(1),st(0)
    fld J; fld qword ptr [rcx]; fmul qword ptr [r10+40]; faddp st(1),st(0)
    fld1; fsubp st(1),st(0); fmulp st(1),st(0); fstp Ni
    fld qword ptr [rcx]; fld J; fld1; fsubp st(1),st(0); fmulp st(1),st(0)
    fld J; fmul st(0),st(0)
    fld J; fmul qword ptr [r10+40]; faddp st(1),st(0)
    fld qword ptr [rdx]; fmul qword ptr [r10+40]; fmul st(0),st(0)
    faddp st(1),st(0); fld1; faddp st(1),st(0); fmulp st(1),st(0); fstp Nr
    fld J; fld qword ptr [rdx]; fmul qword ptr [r10+40]; fsubp st(1),st(0)
    fld1; faddp st(1),st(0)
    fld J; fld qword ptr [rdx]; fmul qword ptr [r10+40]; faddp st(1),st(0)
    fld1; faddp st(1),st(0); fmulp st(1),st(0); fmul st(0),st(0)
    fld qword ptr [r10+40]; fdivrp st(1),st(0)
    fld st(0); fmul Nr; fstp qword ptr [rcx]
    fmul Ni; fstp qword ptr [rdx]
  @SquareRadius:
    fld Radius; fmul st(0),st(0); fstp Radius
    dec r9d; jg @Map

    cmp MapKind,DihedCode; je @Unproject
    fld qword ptr [rcx]; fld qword ptr [rdx]
    fstp qword ptr [rcx]; fstp qword ptr [rdx]
  @Unproject:
    fld qword ptr [rcx]; fmul st(0),st(0)
    fld qword ptr [rdx]; fmul st(0),st(0); faddp st(1),st(0)
    fst Norm; fsqrt; fst Mag
    fsub qword ptr [rdx]; fdiv qword ptr [rcx]; fst Slope
    fmul st(0),st(0); fst Slope2
    fld1; faddp st(1),st(0); fld1; fdivrp st(1),st(0); fst Inv
    fld1; fsub Slope2; fmulp st(1),st(0); fstp CosOmega
    fld Slope; fadd st(0),st(0); fmul Inv; fstp SinOmega
    fld1; fadd Norm; fld qword ptr [r10+40]; fdivrp st(1),st(0); fst Inv
    fmul Mag; fstp SinAngle
    fld Radius; fmul SinOmega; fmul SinAngle
    fld Radius; fmul CosOmega; fmul SinAngle
    fld Inv; fld1
    cmp MapKind,DihedCode; je @DihedZ
    fsubrp st(1),st(0); jmp @ScaleZ
  @DihedZ:
    fsubp st(1),st(0)
  @ScaleZ:
    fmul Radius
    fstp qword ptr [r8]; fstp qword ptr [rdx]; fstp qword ptr [rcx]
    dec r11d; jg @Pass

    mov rax,It
    fld qword ptr [rcx]; fadd qword ptr [rax+TIteration3D.J1]
    fld qword ptr [rdx]; fadd qword ptr [rax+TIteration3D.J2]
    fld qword ptr [r8]; fadd qword ptr [rax+TIteration3D.J3]
    jmp @Store
  @BailRadius:
    fstp st(0)
  @BailMap:
    fstp st(0)
    fld qword ptr [r10+48]; fld st(0); fld st(0)
  @Store:
    fstp qword ptr [r8]; fstp qword ptr [rdx]; fstp qword ptr [rcx]
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r8','r9','r10','r11'];
end;
{$pop}

procedure NativeTgladTetra2(var x, y, z, w: Double; It: TPIteration3D);
begin
  StockTglad(x, y, z, It, tkTetra2);
end;

procedure NativeTgladDihed2(var x, y, z, w: Double; It: TPIteration3D);
begin
  StockTglad(x, y, z, It, tkDihed2);
end;

procedure NativeTgladDihed(var x, y, z, w: Double; It: TPIteration3D);
begin
  StockTglad(x, y, z, It, tkDihed);
end;

procedure NativeTalisTpx(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  N, I: Integer;
  X1, Y1, Z1, X2, Y2, Z2, R1, R2, Norm, Factor: Double;
  Temp, NextX, NextZ, A1, A2, A3, ZMul: Extended;
begin
  P := It^.PVar;
  N := OptionI(P, 68);
  if (N < 2) or (N > 22) then N := 8;
  ZMul := OptionD(P, 16);
  X1 := x;
  Y1 := y;
  Z1 := z;
  R1 := Sqrt(Sqr(Extended(x)) + Sqr(Extended(y)));
  for I := 2 to N do
  begin
    Temp := Sqrt(Sqr(Extended(X1)) + Sqr(Extended(Y1)));
    R2 := Temp;
    NextZ := (Temp * z - Extended(R1) * Z1) * ZMul;
    Factor := -(Extended(Z1) * z / R1 / R2) + 1;
    NextX := (Extended(x) * X1 - Extended(y) * Y1) * Factor;
    Y1 := (Extended(y) * X1 + Extended(x) * Y1) * Factor;
    X1 := NextX;
    Z1 := NextZ;
  end;
  A1 := OptionD(P, 48);
  A2 := OptionD(P, 56);
  A3 := OptionD(P, 64);
  X1 := X1 * A1 + (x * A2 + It^.J1 * A3);
  Y1 := Y1 * A1 + (y * A2 + It^.J2 * A3);
  Z1 := Z1 * A1 + (z * A2 + It^.J3 * A3);
  X2 := Extended(OptionD(P, 24)) + x;
  Y2 := Extended(OptionD(P, 32)) + y;
  Z2 := Extended(OptionD(P, 40)) + z;
  Norm := Sqr(Extended(X2)) + (Sqr(Extended(Y2)) + Sqr(Extended(Z2)));
  R1 := Sqrt(Sqr(Extended(X1)) + Sqr(Extended(Y1)));
  R2 := Sqrt(Sqr(Extended(X2)) + Sqr(Extended(Y2)));
  z := (Extended(R2) * Z1 - Extended(R1) * Z2) / Norm * ZMul;
  Factor := (Extended(Z1) * Z2 / R2 / R1 + 1) / Norm;
  x := (Extended(X1) * X2 + Extended(Y1) * Y2) * Factor;
  y := (Extended(X2) * Y1 - Extended(X1) * Y2) * Factor;
  Temp := 1 - A3;
  x := It^.J1 * Temp + x;
  y := It^.J2 * Temp + y;
  z := It^.J3 * Temp + z;
end;

procedure NativeBulboxP2(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Scale, Fold, Inner, OffX, OffY, OffZ, ZMul, Sum, Blend, A, B, C: Extended;
  R2, R, Rxy, Factor, Inv, InnerWeight, OuterWeight: Double;

  function FoldAxis(V: Extended): Double;
  begin
    Result := Abs(V + Fold) + (-Abs(V - Fold) - V);
  end;

begin
  P := It^.PVar;
  Scale := OptionD(P, 16);
  Fold := OptionD(P, 24);
  Inner := OptionD(P, 32);
  OffX := OptionD(P, 56);
  OffY := OptionD(P, 64);
  OffZ := OptionD(P, 72);
  ZMul := OptionD(P, 80);
  x := FoldAxis(x);
  y := FoldAxis(y);
  z := FoldAxis(z);
  // The inversion uses the radius before scaling and translation.
  Sum := Sqr(Extended(x)) + (Sqr(Extended(y)) + Sqr(Extended(z)));
  R2 := Sum;
  R := Sqrt(Sum);
  x := x * Scale - OffX;
  y := y * Scale - OffY;
  z := z * Scale - OffZ;
  if (OptionI(P, 84) = 0) and (R >= 1) then
  begin
    x := Extended(x) + It^.J1;
    y := Extended(y) + It^.J2;
    z := Extended(z) + It^.J3;
  end
  else
  begin
    Rxy := Sqrt(Sqr(Extended(y)) + Sqr(Extended(x)) + Abs(OptionD(P, 48)));
    Inv := Extended(OptionD(P, 40)) / Sqr(Extended(R2));
    Factor := -Sqr(Extended(z) / Rxy) + 1;
    A := (Sqr(Extended(x)) - Sqr(Extended(y))) * Factor * Inv;
    // Both branches multiply by -x*y, without the documented factor of 2.
    B := -(Extended(x) * y) * Factor * Inv;
    C := -(Extended(z) + z);
    if Inner >= R then
    begin
      x := A + It^.J1;
      y := B + It^.J2;
      z := C * Rxy * Inv * ZMul + It^.J3;
    end
    else
    begin
      Blend := (R - Inner) / (1 - Inner);
      OuterWeight := Blend;
      InnerWeight := 1 - Blend;
      C := C * ZMul * Rxy * Inv;
      z := C * InnerWeight + Extended(z) * OuterWeight + It^.J3;
      y := B * InnerWeight + Extended(y) * OuterWeight + It^.J2;
      x := A * InnerWeight + Extended(x) * OuterWeight + It^.J1;
    end;
  end;
  x := x + OffX;
  y := y + OffY;
  z := z + OffZ;
end;

procedure NativeIkenagabulb(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  AX, AY, AZ, BX, BY, BZ, CX, CY, CZ, CubedX, CubedY, CubedZ, XY2, Factor: Double;
  Three: Extended;

  procedure Multiply(X1, Y1, Z1, X2, Y2, Z2, CrossX: Double;
    out U, V, WOut: Double);
  var
    R1, R2: Double;
    Product, Mult: Extended;
  begin
    R1 := Sqrt(Sqr(Extended(X1)) + Sqr(Extended(Y1)));
    R2 := Sqrt(Sqr(Extended(X2)) + Sqr(Extended(Y2)));
    Product := Extended(R1) * R2;
    // FCOM followed by JNZ takes the special case for zero and unordered.
    if (Product = 0) or IsNaN(Product) then
    begin
      U := -Extended(Z1) * Z2;
      V := Extended(Z1) * Z2;
    end
    else
    begin
      Mult := 1 - Extended(Z1) * Z2 / Product;
      U := Mult * (Extended(X1) * X2 - Extended(Y1) * Y2);
      V := Mult * (Extended(X2) * Y1 + Extended(CrossX) * Y2);
    end;
    WOut := Extended(R1) * Z2 + Extended(R2) * Z1;
  end;

begin
  P := It^.PVar;
  Three := PDouble(P)^;
  Multiply(x, y, z, OptionD(P, 16), OptionD(P, 24), OptionD(P, 32),
    x, AX, AY, AZ);
  // The second product at 0x1f8 uses the previous Z in the Y cross term.
  Multiply(AX, AY, AZ, It^.J1, It^.J2, It^.J3, AZ, CX, CY, CZ);
  Multiply(x, y, z, OptionD(P, 40), OptionD(P, 48), OptionD(P, 56),
    x, BX, BY, BZ);
  CX := Extended(CX) - BX - It^.J1;
  CY := Extended(CY) - BY - It^.J2;
  // The stock cube overwrites the Z difference at [ebp-0x34]. The final
  // add reads the original second product at [ebp-0x1c], leaving CZ intact.
  XY2 := Sqr(Extended(x)) + Sqr(Extended(y));
  if XY2 = 0 then
  begin
    CubedX := 0;
    CubedY := 0;
  end
  else
  begin
    Factor := 1 - z * Three * z / XY2;
    CubedX := (Sqr(Extended(x)) - y * Three * y) * (Extended(Factor) * x);
    CubedY := (x * Three * x - Sqr(Extended(y))) * (Extended(Factor) * y);
  end;
  CubedZ := (XY2 * Three - Sqr(Extended(z))) * z;
  x := Extended(CX) + CubedX;
  y := Extended(CY) + CubedY;
  z := Extended(CubedZ) + CZ;
end;
