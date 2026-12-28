// These formulas share two packed 3x3 rotations. Their fold order and
// the point at which the scale is applied differ.
procedure NativeHalfOctIFS(var x, y, z, w: Double; It: TPIteration3D);
var A, B, C: Extended;
begin
  A := x; B := y; C := z;
  PolyRotate(A, B, C, It^.PVar, 44);
  if A < B then PolySwap(A, B);
  A := -A;
  if A >= B then PolySwap(A, B);
  A := -A;
  if A >= C then PolySwap(A, C);
  A := -A;
  PolyRotate(A, B, C, It^.PVar, 80);
  FinishPoly(x, y, z, w, A, B, C, It^.PVar);
end;

procedure NativeSierpinski3(var x, y, z, w: Double; It: TPIteration3D);
var A, B, C: Extended;
begin
  A := x; B := y; C := z;
  PolyRotate(A, B, C, It^.PVar, 44);
  PolySierpinskiFold(A, B, C);
  PolyRotate(A, B, C, It^.PVar, 80);
  FinishPoly(x, y, z, w, A, B, C, It^.PVar);
end;

procedure NativeOctaFullIFS(var x, y, z, w: Double; It: TPIteration3D);
var A, B, C: Extended;
begin
  A := Abs(x); B := Abs(y); C := Abs(z);
  PolyRotate(A, B, C, It^.PVar, 44);
  if A >= B then PolySwap(A, B);
  if A >= C then PolySwap(A, C);
  if B >= C then PolySwap(B, C);
  PolySwap(A, B);
  PolyRotate(A, B, C, It^.PVar, 80);
  FinishPoly(x, y, z, w, A, B, C, It^.PVar);
end;

procedure NativeMengerKoch(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  A, B, C: Extended;
begin
  P := It^.PVar;
  A := Abs(x); B := Abs(y); C := Abs(z);
  PolyRotate(A, B, C, P, 44);
  PolySortDescending(A, B, C);
  A := Abs(OptionD(P, 120) - A);
  B := Abs(B - OptionD(P, 128));
  PolyRotate(A, B, C, P, 80);
  FinishPoly(x, y, z, w, A, B, C, P, True);
end;

procedure NativeSierpinskiFull(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  A, B, C, Edge: Extended;
begin
  P := It^.PVar;
  A := x; B := y; C := z;
  PolyRotate(A, B, C, P, 44);
  if OptionI(P, 132) = 0 then
  begin
    PolySortDescending(A, B, C);
    PolySierpinskiFold(B, A, C);
  end
  else
  begin
    PolySierpinskiFold(A, B, C);
    PolySortDescending(A, B, C);
    PolySwap(A, B);
  end;
  Edge := OptionD(P, 120);
  if Edge > 0 then B := Edge - Abs(Edge - B);
  Edge := OptionD(P, 128);
  if Edge > 0 then A := Edge - Abs(Edge - A);
  PolyRotate(A, B, C, P, 80);
  FinishPoly(x, y, z, w, A, B, C, P);
end;

procedure BiFoldKoch(var x, y, z, w: Double; P: Pointer; Octa: Boolean);
var
  A, B, C, Scale, Shift, Fold: Extended;
begin
  Scale := OptionD(P, 16);
  Shift := Scale - 1;
  A := Abs(x); B := Abs(y); C := Abs(z);
  PolyRotate(A, B, C, P, 44);
  PolySortDescending(A, B, C);
  w := w * Scale;
  if not Octa then
  begin
    A := A * Scale;
    B := B * Scale;
    C := C * Scale;
  end;
  A := A - Shift * OptionD(P, 128);
  Fold := Shift * OptionD(P, 120);
  A := Abs(A + Fold) + (-Abs(A - Fold) - A);
  if Octa and (OptionI(P, 132) <> 0) then A := Abs(A);
  PolySortDescending(A, B, C);
  PolyRotate(A, B, C, P, 80);
  if Octa then
  begin
    x := (A - Shift * OptionD(P, 24)) * Scale;
    y := (B - Shift * OptionD(P, 32)) * Scale;
    z := (C - Shift * OptionD(P, 40)) * Scale;
  end
  else
  begin
    x := B - Shift * OptionD(P, 32);
    y := A - Shift * OptionD(P, 40);
    z := Shift * OptionD(P, 24) - C;
  end;
end;

procedure NativeCrossBiFold(var x, y, z, w: Double; It: TPIteration3D);
begin
  BiFoldKoch(x, y, z, w, It^.PVar, False);
end;

procedure NativeOctKoch(var x, y, z, w: Double; It: TPIteration3D);
begin
  BiFoldKoch(x, y, z, w, It^.PVar, True);
end;

procedure NativeJCube3(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  G, Alpha, Small, Large, Edge, Scale, CX, CY, CZ: Double;
  Offset: Integer;
begin
  P := It^.PVar;
  G := OptionD(P, 80);
  Alpha := G - 1 + OptionD(P, 16);
  Large := Alpha * OptionD(P, 24);
  Small := 1 / Large;
  Edge := 1 - G * Small;
  x := Abs(x); y := Abs(y); z := Abs(z);
  if x >= y then ExchangeStockAxes(x, y);
  if x < z then ExchangeStockAxes(x, z);
  if y >= z then ExchangeStockAxes(y, z);
  ExchangeStockAxes(x, y);
  if (Small >= x) and (y >= x + Edge) then
  begin
    Offset := 32;
    Scale := Large;
  end
  else
  begin
    Offset := 56;
    Scale := Alpha;
  end;
  CX := OptionD(P, Offset);
  CY := OptionD(P, Offset + 8);
  CZ := OptionD(P, Offset + 16);
  x := (x - CX) * Scale + CX;
  y := (y - CY) * Scale + CY;
  z := (z - CZ) * Scale + CZ;
  w := w * Scale;
end;

procedure NativeMengerSmt(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  A, B, C, Scale, OffsetZ, Lines, Edges: Extended;

  function SoftAbs(V, Smooth: Extended): Extended; inline;
  begin
    if Smooth < 0 then Result := Abs(V) * Sqr(V) / (Sqr(V) - Smooth)
    else Result := Sqrt(Sqr(V) + Smooth);
  end;

  procedure SortPair(var Left, Right: Extended); inline;
  var Diff, Delta: Extended;
  begin
    Diff := Left - Right;
    Delta := (Diff - SoftAbs(Diff, Edges)) * PDouble(P)^;
    Left := Left - Delta;
    Right := Right + Delta;
  end;

begin
  P := It^.PVar;
  Lines := OptionD(P, 84);
  Edges := OptionD(P, 92);
  A := SoftAbs(x, Lines);
  B := SoftAbs(y, Lines);
  C := SoftAbs(z, Lines);
  SortPair(A, B);
  SortPair(A, C);
  SortPair(B, C);
  PolyRotate(A, B, C, P, 44);
  Scale := OptionD(P, 16);
  w := w * Scale;
  x := A * Scale - (Scale - 1) * OptionD(P, 24);
  y := B * Scale - (Scale - 1) * OptionD(P, 32);
  OffsetZ := (Scale - 1) / Scale * OptionD(P, 40);
  z := (OffsetZ - SoftAbs(C - OffsetZ, Lines)) * Scale;
end;

procedure NativeDodecahedronIFSex(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  A, B, C, NX, NY, NZ, M, Scale: Extended;
  I, Style: Integer;

  procedure RotateSecond;
  begin
    PolyRotate(B, A, C, P, 80);
  end;

begin
  P := It^.PVar;
  A := x; B := y; C := z;
  PolyRotate(A, B, C, P, 44);
  NX := OptionD(P, 120) - 1;
  NY := 1 / NX;
  NZ := -1;
  M := 1 / Sqrt(Sqr(NX) + (Sqr(NY) + Sqr(NZ)));
  NX := NX * M;
  NY := NY * M;
  NZ := NZ * M;
  Style := OptionI(P, 124);
  for I := 0 to 6 do
  begin
    M := A * NX + (B * NY + C * NZ);
    if not (M >= 0) then
    begin
      M := -(M + M);
      A := A + M * NX;
      B := B + M * NY;
      C := C + M * NZ;
    end;
    if I = Style then RotateSecond;
    M := NX; NX := NZ; NZ := NY; NY := M;
  end;
  Scale := OptionD(P, 16);
  w := w * Scale;
  // This version exchanges the X and Y center offsets.
  A := A * Scale - (Scale - 1) * OptionD(P, 32);
  B := B * Scale - (Scale - 1) * OptionD(P, 24);
  C := C * Scale - (Scale - 1) * OptionD(P, 40);
  if Style = 7 then RotateSecond;
  x := A; y := B; z := C;
end;
