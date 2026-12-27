// The stock x87 formulas keep the point in registers across rotations and
// folds. Use Extended throughout those operations and round at orbit stores.
procedure PolyRotate(var A, B, C: Extended; P: Pointer; MatrixAt: PtrUInt); inline;
var
  M: PSingle;
  RX, RY: Extended;
begin
  M := PSingle(PByte(P) - MatrixAt);
  RX := A * M[0] + B * M[-1] + C * M[-2];
  RY := A * M[-3] + B * M[-4] + C * M[-5];
  C := A * M[-6] + B * M[-7] + C * M[-8];
  A := RX;
  B := RY;
end;

procedure PolyRotateAround(var A, B, C: Extended; P: Pointer;
  MatrixAt, CenterAt: PtrUInt);
var
  DX, DY, DZ: Extended;
begin
  DX := OptionD(P, CenterAt);
  DY := OptionD(P, CenterAt + 8);
  DZ := OptionD(P, CenterAt + 16);
  A := A + DX;
  B := B + DY;
  C := C + DZ;
  PolyRotate(A, B, C, P, MatrixAt);
  A := A - DX;
  B := B - DY;
  C := C - DZ;
end;

procedure PolySwap(var A, B: Extended); inline;
var
  T: Extended;
begin
  T := A;
  A := B;
  B := T;
end;

procedure PolySortDescending(var A, B, C: Extended); inline;
begin
  if not (A >= B) then PolySwap(A, B);
  if not (A >= C) then PolySwap(A, C);
  if not (B >= C) then PolySwap(B, C);
end;

procedure PolySierpinskiFold(var A, B, C: Extended); inline;
begin
  A := -A;
  if A >= B then PolySwap(A, B);
  if A >= C then PolySwap(A, C);
  A := -A;
  B := -B;
  if B >= C then PolySwap(B, C);
  B := -B;
end;

procedure FinishPoly(var x, y, z, w: Double; A, B, C: Extended; P: Pointer;
  FoldZ: Boolean = False); inline;
var
  Scale, OffsetZ: Extended;
begin
  Scale := OptionD(P, 16);
  w := w * Scale;
  x := A * Scale - (Scale - 1) * OptionD(P, 24);
  y := B * Scale - (Scale - 1) * OptionD(P, 32);
  C := C * Scale;
  OffsetZ := (Scale - 1) * OptionD(P, 40);
  if not FoldZ or not (OffsetZ * OptionD(P, 8) > C) then C := C - OffsetZ;
  z := C;
end;

procedure NativeGenIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  A, B, C, Scale: Extended;
begin
  P := It^.PVar;
  A := x;
  B := y;
  C := z;
  if OptionI(P, 20) <> 0 then A := Abs(A);
  if OptionI(P, 24) <> 0 then B := Abs(B);
  if OptionI(P, 28) <> 0 then C := Abs(C);
  A := A + OptionS(P, 32);
  B := B + OptionS(P, 36);
  C := C + OptionS(P, 40);
  PolyRotate(A, B, C, P, 44);
  Scale := OptionD(P, 16);
  w := Scale * w;
  x := A * Scale + It^.J1;
  y := B * Scale + It^.J2;
  z := C * Scale + It^.J3;
end;

procedure NativeCantorIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  A, B, C: Extended;
begin
  A := Abs(x);
  B := Abs(y);
  C := Abs(z);
  PolyRotate(A, B, C, It^.PVar, 44);
  PolySierpinskiFold(A, B, C);
  // Cantor and koch_oct exchange X and Y around the second rotation.
  PolyRotate(B, A, C, It^.PVar, 80);
  FinishPoly(x, y, z, w, A, B, C, It^.PVar);
end;

procedure NativeSierpinski3alt(var x, y, z, w: Double; It: TPIteration3D);
var
  A, B, C: Extended;
begin
  A := x;
  B := y;
  C := z;
  PolySierpinskiFold(A, B, C);
  PolyRotateAround(A, B, C, It^.PVar, 68, 48);
  FinishPoly(x, y, z, w, A, B, C, It^.PVar);
end;

procedure NativeOctahedronIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  A, B, C: Extended;

  procedure FoldPair(var V: Extended);
  begin
    if not (A >= V) then PolySwap(A, V);
    A := -A;
    if A >= V then PolySwap(A, V);
    A := -A;
  end;

begin
  A := x;
  B := y;
  C := z;
  PolyRotate(A, B, C, It^.PVar, 44);
  FoldPair(B);
  FoldPair(C);
  PolyRotate(A, B, C, It^.PVar, 80);
  FinishPoly(x, y, z, w, A, B, C, It^.PVar);
end;

procedure NativeDodecahedronIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  K: PDouble;
  I: Integer;
  A, B, C, Dot: Extended;
begin
  K := PDouble(It^.PVar);
  A := x;
  B := y;
  C := z;
  PolyRotate(A, B, C, It^.PVar, 44);
  A := Abs(A);
  B := Abs(B);
  C := Abs(C);
  for I := 1 to 3 do
  begin
    Dot := A * K[0] + B * K[1] + C * K[2];
    if not (Dot >= 0) then
    begin
      Dot := Dot + Dot;
      A := A - K[0] * Dot;
      B := B - K[1] * Dot;
      C := C - K[2] * Dot;
    end;
    B := Abs(B);
    C := Abs(C);
  end;
  PolyRotate(A, B, C, It^.PVar, 80);
  FinishPoly(x, y, z, w, A, B, C, It^.PVar);
end;

procedure NativeIcosahedronIFS(var x, y, z, w: Double; It: TPIteration3D);
begin
  // Both stock files use the same reflection code with different defaults.
  NativeDodecahedronIFS(x, y, z, w, It);
end;

procedure NativeKochOct(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  A, B, C, Scale, Fold: Extended;
begin
  P := It^.PVar;
  A := Abs(x);
  B := Abs(y);
  C := Abs(z);
  PolyRotate(A, B, C, P, 44);
  if A >= B then PolySwap(A, B);
  if A >= C then PolySwap(A, C);
  if B >= C then PolySwap(B, C);
  PolyRotate(B, A, C, P, 80);
  Scale := OptionD(P, 16);
  w := w * Scale;
  Fold := OptionD(P, 120);
  A := A * Scale;
  A := Abs(Fold + A) - Abs(Fold - A) - A;
  x := A - (Scale - 1) * OptionD(P, 24);
  y := B * Scale - (Scale - 1) * OptionD(P, 32);
  z := C * Scale - (Scale - 1) * OptionD(P, 40);
end;

procedure NativeKochCube(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  A, B, C, Scale, Stretch, Fold, Three: Extended;
  Lower, Upper, NearFace, FarFace: Double;
begin
  P := It^.PVar;
  Scale := OptionD(P, 16);
  Stretch := OptionD(P, 24);
  Fold := OptionD(P, 32);
  Three := PDouble(P)[1];
  x := Abs(x) * Three;
  y := Abs(y) * Three;
  z := Abs(z) * Three;
  w := w * Three / Stretch * Scale;
  if y > x then ExchangeStockAxes(x, y);
  if z > x then ExchangeStockAxes(x, z);
  if not (y > z) then ExchangeStockAxes(y, z);
  A := Extended(x) + OptionD(P, 40);
  B := Extended(y) + OptionD(P, 48);
  C := Extended(z) + OptionD(P, 56);
  PolyRotate(A, B, C, P, 60);
  x := A;
  y := B;
  z := C;
  z := Fold - Abs(Fold - z);

  Upper := Three + Stretch;
  Lower := Three - Stretch;
  NearFace := x - Lower;
  FarFace := x - Upper;
  if y > NearFace then
  begin
    x := NearFace;
    y := y - Lower;
  end
  else if y > FarFace then
  begin
    x := y;
    y := FarFace;
  end
  else x := FarFace;
  x := x * Scale / Stretch;
  y := y * Scale / Stretch;
  z := z * Scale;
end;

procedure FinishPolyMenger(var x, y, z, w: Double; A, B, C: Extended;
  P: Pointer); inline;
var
  Scale, OffsetZ: Extended;
begin
  Scale := OptionD(P, 16);
  w := w * Scale;
  x := A * Scale - (Scale - 1) * OptionD(P, 24);
  y := B * Scale - (Scale - 1) * OptionD(P, 32);
  OffsetZ := (Scale - 1) / Scale * OptionD(P, 40);
  z := (OffsetZ - Abs(C - OffsetZ)) * Scale;
end;

procedure StockMengerIFS(var x, y, z, w: Double; P: Pointer; MoveCenter: Boolean);
var
  A, B, C: Extended;
begin
  A := Abs(x);
  B := Abs(y);
  C := Abs(z);
  PolySortDescending(A, B, C);
  if MoveCenter then PolyRotateAround(A, B, C, P, 44, 84)
  else PolyRotate(A, B, C, P, 44);
  FinishPolyMenger(x, y, z, w, A, B, C, P);
end;

procedure NativeMengerIFS(var x, y, z, w: Double; It: TPIteration3D);
begin
  StockMengerIFS(x, y, z, w, It^.PVar, False);
end;

procedure NativeMengerIFSplus(var x, y, z, w: Double; It: TPIteration3D);
begin
  StockMengerIFS(x, y, z, w, It^.PVar, True);
end;

procedure NativeMengerKochV2(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  A, B, C, Edge: Extended;
begin
  P := It^.PVar;
  A := Abs(x);
  B := Abs(y);
  C := Abs(z);
  PolyRotate(A, B, C, P, 44);
  PolySortDescending(A, B, C);
  Edge := OptionD(P, 120);
  if not (0 >= Edge) then A := Edge - Abs(Edge - A);
  Edge := OptionD(P, 128);
  if not (0 >= Edge) then B := Edge - Abs(Edge - B);
  PolyRotate(A, B, C, P, 80);
  FinishPoly(x, y, z, w, A, B, C, P, True);
end;

procedure NativeMengerHyper(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  A, B, C, DX, DY, DZ, R2, Multiplier: Extended;
  MaxRadius, MinRadius, CenterMul, Outer, Inner: Extended;
begin
  P := It^.PVar;
  MaxRadius := OptionD(P, 72);
  MinRadius := OptionD(P, 80);
  CenterMul := OptionD(P, 88);
  A := Abs(x);
  B := Abs(y);
  C := Abs(z);
  R2 := Sqr(A) + Sqr(B) + Sqr(C);
  Outer := MaxRadius * CenterMul;
  if Outer >= R2 then
  begin
    Inner := MinRadius * CenterMul;
    if Inner >= R2 then R2 := Inner;
    Multiplier := Outer / R2;
  end
  else Multiplier := 1;
  A := A * Multiplier;
  B := B * Multiplier;
  C := C * Multiplier;

  // The first inversion leaves Z,X,Y on the x87 stack for the first fold.
  PolySortDescending(C, A, B);
  DX := OptionD(P, 48);
  DY := OptionD(P, 56);
  DZ := OptionD(P, 64);
  A := A + DY;
  C := C + DX;
  B := B + DZ;
  R2 := Sqr(A) + Sqr(C) + Sqr(B);
  if R2 >= MaxRadius then Multiplier := 1
  else if R2 >= MinRadius then Multiplier := MaxRadius / R2
  else Multiplier := MaxRadius / MinRadius;
  A := A * Multiplier - DY;
  C := C * Multiplier - DX;
  B := B * Multiplier - DZ;
  if OptionI(P, 92) <> 0 then
  begin
    PolySortDescending(A, C, B);
    PolySwap(A, C);
  end;
  // Only the final Menger scale contributes to w.
  FinishPolyMenger(x, y, z, w, C, A, B, P);
end;
