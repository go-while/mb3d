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

type
  TStockPinski4Kind = (pkMix4, pkMix4ex, pkSierpinski4ex);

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
  SierpFold(x, y);
  SierpFold(x, z);
  SierpFold(y, z);
  SierpFold(x, w);
  SierpFold(y, w);
  SierpFold(z, w);
  A := x;
  B := y;
  C := z;
  D := w;
  if Kind <> pkMix4 then
  begin
    // Both extended formulas use the second offset for X and the first for Y.
    A := A + OptionD(P, 128);
    B := B + OptionD(P, 120);
    C := C + OptionD(P, 136);
    D := D + OptionD(P, 144);
  end;
  x := Row(52);
  y := Row(68);
  z := Row(84);
  RotW := Row(100);
  // MixPinski keeps the last row in an x87 register through the scale.
  if Kind = pkSierpinski4ex then
  begin
    w := RotW;
    RotW := w;
  end;
  A := x;
  B := y;
  C := z;
  D := RotW;
  if Kind <> pkMix4 then
  begin
    A := A - OptionD(P, 128);
    B := B - OptionD(P, 120);
    C := C - OptionD(P, 136);
    D := D - OptionD(P, 144);
  end;
  Scale := OptionD(P, 16);
  It^.Deriv1 := It^.Deriv1 * Scale;
  Delta := Scale - 1;
  if Kind = pkSierpinski4ex then
  begin
    Delta := -Delta;
    x := OptionD(P, 24) * Delta + A * Scale;
    y := OptionD(P, 32) * Delta + B * Scale;
    z := OptionD(P, 40) * Delta + C * Scale;
    w := OptionD(P, 48) * Delta + D * Scale;
  end
  else
  begin
    // The MixPinski binaries exchange X and Y and use the full Z offset.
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
