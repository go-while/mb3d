procedure NativeABoxSphereOffset4d(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  OffX, OffY, OffZ, OffW: Double;
  Edge, A, B, C, D, R, Scale: Extended;

  function Fold(V: Extended): Extended;
  begin
    Result := Abs(V + Edge) - (Abs(V - Edge) + V);
  end;

begin
  P := It^.PVar;
  Edge := OptionD(P, 40);
  OffX := OptionD(P, 48);
  OffY := OptionD(P, 56);
  OffZ := OptionD(P, 64);
  OffW := OptionD(P, 72);
  A := Fold(x) - OffX;
  B := Fold(y) - OffY;
  C := Fold(z) - OffZ;
  D := Fold(w) - OffW;
  R := Sqr(C) + Sqr(B) + Sqr(A) + Sqr(D);
  if not (R >= OptionD(P, 32)) then Scale := OptionD(P, 24)
  else if R <= 1 then Scale := OptionD(P, 16) / R
  else Scale := OptionD(P, 16);
  It^.Deriv1 := It^.Deriv1 * Scale;
  z := C * Scale + It^.J3 + OffZ;
  y := B * Scale + It^.J2 + OffY;
  x := A * Scale + It^.J1 + OffX;
  w := D * Scale + OptionD(P, 80) + OffW + ExtIteration(It)^.J4;
end;

procedure NativeAexion1(var x, y, z, w: Double; It: TPIteration3D);
var
  Add, XY, ZW, DiffXY, DiffZW: Extended;

  procedure Quadray(var A, B, C, D: Double);
  var
    U, V, T: Extended;
  begin
    U := A;
    V := B;
    T := C;
    A := Abs(U + V + T) + Add;
    B := Abs(T - U - V) + Add;
    C := Abs(V - U - T) + Add;
    D := Abs(U - V - T) + Add;
  end;

begin
  if It^.bFirstIt = 0 then
  begin
    Inc(It^.bFirstIt);
    Add := OptionD(It^.PVar, 16);
    Quadray(x, y, z, w);
    Quadray(It^.J1, It^.J2, It^.J3, ExtIteration(It)^.J4);
  end;
  ZW := Extended(z) * w;
  ZW := ZW + ZW;
  XY := Extended(x) * y;
  XY := XY + XY;
  DiffXY := Sqr(Extended(x)) - Sqr(Extended(y));
  DiffZW := Sqr(Extended(z)) - Sqr(Extended(w));
  x := DiffXY + ZW + It^.J1;
  y := ZW - DiffXY + It^.J2;
  z := DiffZW + XY + It^.J3;
  w := XY - DiffZW + ExtIteration(It)^.J4;
end;

procedure NativeMakin4Dp2a(var x, y, z, w: Double; It: TPIteration3D);
var
  A, B, AB, NextZ, NextW, S, T, Factor: Extended;
begin
  NextZ := Extended(x) * z - Extended(y) * w;
  NextW := Extended(x) * w + Extended(y) * z;
  S := Sqr(Extended(x)) + Sqr(Extended(y));
  T := Sqr(Extended(z)) + Sqr(Extended(w));
  // The comparison selects the second complex pair on a tie.
  if T >= S then
  begin
    Factor := S / T - 1;
    A := z;
    B := w;
  end
  else
  begin
    Factor := -(T / S) + 1;
    A := x;
    B := y;
  end;
  // All four results are stored as Doubles before adding the Julia vector.
  AB := A * B;
  y := (AB + AB) * Factor;
  x := (Sqr(A) - Sqr(B)) * Factor;
  w := NextW + NextW;
  z := NextZ + NextZ;
  x := It^.J1 + x;
  y := It^.J2 + y;
  z := It^.J3 + z;
  w := Extended(ExtIteration(It)^.J4) + OptionD(It^.PVar, 16) + w;
end;

procedure FoldMenger4(var x, y, z, w: Double; Octa: Boolean);
begin
  x := Abs(x);
  y := Abs(y);
  z := Abs(z);
  w := Abs(w);
  if x < y then ExchangeStockAxes(x, y);
  if x < z then ExchangeStockAxes(x, z);
  if not Octa and (y < z) then ExchangeStockAxes(y, z);
  if y < w then ExchangeStockAxes(y, w);
  if x < w then ExchangeStockAxes(x, w);
  if z < w then ExchangeStockAxes(z, w);
  // The original stack enters the rotation as Y,X,Z,W or Z,X,Y,W.
  ExchangeStockAxes(x, y);
  if Octa then ExchangeStockAxes(x, z);
end;

procedure FoldHalfOct4(var x, y, z, w: Double; Second: Boolean);
begin
  SierpFold(x, y);
  if x < y then ExchangeStockAxes(x, y);
  SierpFold(x, z);
  if x >= z then ExchangeStockAxes(x, z);
  if Second then
  begin
    SierpFold(x, w);
    if x >= w then ExchangeStockAxes(x, w);
  end
  else
  begin
    if x >= w then ExchangeStockAxes(x, w);
    if y >= w then ExchangeStockAxes(y, w);
    if z < w then ExchangeStockAxes(z, w);
  end;
end;

type
  TStockPinski4Kind = (pkMix4, pkMix4ex, pkSierpinski4ex, pkSierpinski4,
    pkMenger4, pkOctahedron4, pkHalfOct4a, pkHalfOct4b, pkMenger4ex);

procedure StockPinski4(var x, y, z, w: Double; It: TPIteration3D;
  Kind: TStockPinski4Kind);
var
  P: Pointer;
  A, B, C, D, RotW, Scale, Delta, Edge: Extended;

  function Row(Offset: PtrUInt): Extended;
  begin
    Result := A * OptionS(P, Offset) + B * OptionS(P, Offset + 4)
      + C * OptionS(P, Offset + 8) + D * OptionS(P, Offset + 12);
  end;

begin
  P := It^.PVar;
  case Kind of
    pkMenger4, pkMenger4ex, pkOctahedron4:
      FoldMenger4(x, y, z, w, Kind = pkOctahedron4);
    pkHalfOct4a, pkHalfOct4b:
      FoldHalfOct4(x, y, z, w, Kind = pkHalfOct4b);
    else
    begin
      SierpFold(x, y);
      SierpFold(x, z);
      SierpFold(y, z);
      SierpFold(x, w);
      SierpFold(y, w);
      SierpFold(z, w);
    end;
  end;
  A := x;
  B := y;
  C := z;
  D := w;
  if Kind in [pkMix4ex, pkSierpinski4ex, pkMenger4ex] then
  begin
    // The extended formulas use the second offset for X and the first for Y.
    A := A + OptionD(P, 128);
    B := B + OptionD(P, 120);
    C := C + OptionD(P, 136);
    D := D + OptionD(P, 144);
  end;
  x := Row(52);
  y := Row(68);
  z := Row(84);
  RotW := Row(100);
  // MixPinski and Menger keep the last row in an x87 register through the scale.
  if not (Kind in [pkMix4, pkMix4ex, pkMenger4, pkMenger4ex]) then
  begin
    w := RotW;
    RotW := w;
  end;
  A := x;
  B := y;
  C := z;
  D := RotW;
  if Kind in [pkMix4ex, pkSierpinski4ex, pkMenger4ex] then
  begin
    A := A - OptionD(P, 128);
    B := B - OptionD(P, 120);
    C := C - OptionD(P, 136);
    D := D - OptionD(P, 144);
  end;
  Scale := OptionD(P, 16);
  It^.Deriv1 := It^.Deriv1 * Scale;
  Delta := Scale - 1;
  if not (Kind in [pkMix4, pkMix4ex, pkMenger4, pkMenger4ex]) then
  begin
    Delta := -Delta;
    x := OptionD(P, 24) * Delta + A * Scale;
    y := OptionD(P, 32) * Delta + B * Scale;
    z := OptionD(P, 40) * Delta + C * Scale;
    w := OptionD(P, 48) * Delta + D * Scale;
  end
  else
  begin
    // The MixPinski and Menger binaries exchange X and Y and use the full Z offset.
    w := D * Scale - Delta * OptionD(P, 48);
    y := A * Scale - Delta * OptionD(P, 32);
    x := B * Scale - Delta * OptionD(P, 24);
    Edge := Delta / Scale * OptionD(P, 40);
    z := (Edge - Abs(C - Edge)) * Scale;
  end;
end;

procedure NativeMixPinski4(var x, y, z, w: Double; It: TPIteration3D);
begin
  StockPinski4(x, y, z, w, It, pkMix4);
end;

procedure NativeMixPinski4ex(var x, y, z, w: Double; It: TPIteration3D);
begin
  StockPinski4(x, y, z, w, It, pkMix4ex);
end;

procedure NativeSierpinski4ex(var x, y, z, w: Double; It: TPIteration3D);
begin
  StockPinski4(x, y, z, w, It, pkSierpinski4ex);
end;

procedure NativeSierpinski4(var x, y, z, w: Double; It: TPIteration3D);
begin
  StockPinski4(x, y, z, w, It, pkSierpinski4);
end;

procedure NativeMenger4(var x, y, z, w: Double; It: TPIteration3D);
begin
  StockPinski4(x, y, z, w, It, pkMenger4);
end;

procedure NativeOctahedron4(var x, y, z, w: Double; It: TPIteration3D);
begin
  StockPinski4(x, y, z, w, It, pkOctahedron4);
end;

procedure NativeHalfOct4a(var x, y, z, w: Double; It: TPIteration3D);
begin
  StockPinski4(x, y, z, w, It, pkHalfOct4a);
end;

procedure NativeHalfOct4b(var x, y, z, w: Double; It: TPIteration3D);
begin
  StockPinski4(x, y, z, w, It, pkHalfOct4b);
end;

procedure NativeMenger4ex(var x, y, z, w: Double; It: TPIteration3D);
begin
  StockPinski4(x, y, z, w, It, pkMenger4ex);
end;

procedure NativeABoxMod4d(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Edge, R, Scale: Double;
begin
  P := It^.PVar;
  Edge := OptionD(P, 24);
  x := Abs(x + Edge) - Edge;
  y := Abs(y + Edge) - Edge;
  z := Abs(z + Edge) - Edge;
  w := Abs(w + Edge) - Edge;
  Scale := OptionD(P, 16);
  R := Sqr(w) + Sqr(z) + Sqr(y) + Sqr(x) + PDouble(P)^;
  if R <= 1 then Scale := Scale / R;
  It^.Deriv1 := It^.Deriv1 * Scale;
  x := x * Scale + It^.J1;
  y := y * Scale + It^.J2;
  z := z * Scale + It^.J3;
  w := w * Scale + ExtIteration(It)^.J4 + OptionD(P, 32);
end;

procedure NativeABoxVaryScale4d(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Axis: array[0..3] of Double;
  Values: PDouble;
  Edge, Scale, MinR2, WAdd, Derivative, JX, JY, JZ, JW: Double;
  Exponent: Single;
  SavedCW, TargetCW: Word;
begin
  P := It^.PVar;
  SurfVaryScale(It, 48);
  Scale := It^.VaryScale;
  MinR2 := OptionD(P, 32);
  Edge := OptionD(P, 40);
  Exponent := OptionS(P, 52);
  WAdd := OptionD(P, 60);
  Derivative := It^.Deriv1;
  JX := It^.J1; JY := It^.J2; JZ := It^.J3; JW := ExtIteration(It)^.J4;
  Axis[0] := w; Axis[1] := x; Axis[2] := y; Axis[3] := z;
  Values := @Axis[0];

  // Keep the folded axes and radius on the x87 stack. A nonzero
  // coordinate can square below Double range, then a negative radius
  // power selects the outer scale. A true zero takes the inner scale.
  {$push}
  {$asmmode intel}
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov r10,Values
    xor ecx,ecx
  @Fold:
    // Abs(V + Edge) - (Abs(V - Edge) + V)
    fld qword ptr [r10+rcx*8]
    fld st(0); fsub Edge; fabs; fadd st(0),st(1)
    fxch st(1); fadd Edge; fabs; fsubrp st(1),st(0)
    inc ecx; cmp ecx,4; jb @Fold

    // Z, Y, X, W. Sum in the same order as the Win32 callback.
    fld st(0); fmul st(0),st(1)
    fld st(2); fmul st(0),st(3); faddp
    fld st(3); fmul st(0),st(4); faddp
    fld st(4); fmul st(0),st(5); faddp
    cmp dword ptr Exponent,$3F800000
    je @Radius
    fldln2; fxch st(1); fyl2x
    fmul Exponent; fldl2e; fmulp
    fld st(0); frndint; fsub st(1),st(0); fxch st(1)
    f2xm1; fld1; faddp; fscale; fstp st(1)
  @Radius:
    fcom MinR2; fnstsw ax; test ah,1; jnz @Inner
    fld1; fcom st(1); fnstsw ax; fstp st(0)
    test ah,1; jnz @Outer
    fdivr Scale
    jmp @Apply
  @Inner:
    fstp st(0); fld Scale; fdiv MinR2
    jmp @Apply
  @Outer:
    fstp st(0); fld Scale
  @Apply:
    fld Derivative; fmul st(0),st(1); fstp Derivative
    fmul st(4),st(0); fmul st(3),st(0); fmul st(2),st(0); fmulp
    fadd JZ; fstp qword ptr [r10+24]
    fadd JY; fstp qword ptr [r10+16]
    fadd JX; fstp qword ptr [r10+8]
    fadd WAdd; fadd JW; fstp qword ptr [r10]
    fnclex; fldcw SavedCW
  end ['rax','rcx','r10'];
  {$pop}
  It^.Deriv1 := Derivative;
  x := Axis[1]; y := Axis[2]; z := Axis[3]; w := Axis[0];
end;
