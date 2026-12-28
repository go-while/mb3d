procedure NativeCrossMenger(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  A, B, D, Scale: Double;
begin
  P := It^.PVar;
  y := Abs(y);
  z := Abs(z);
  A := OptionS(P, 80);
  B := OptionS(P, 84);
  D := x * A + y * B;
  D := -(D + Abs(D));
  x := x + D * A;
  y := Abs(y + D * B);
  if not (z >= y) then ExchangeStockAxes(y, z);
  y := Abs(y - OptionD(P, 92)) + OptionD(P, 92);
  // CrossMenger exchanges the two horizontal axes on each side of Rotate.
  RotateStock(y, x, z, P, 44);
  Scale := OptionD(P, 16);
  w := w * Scale;
  x := (x - OptionD(P, 24)) * Scale + OptionD(P, 24);
  y := (y - OptionD(P, 32)) * Scale + OptionD(P, 32);
  z := (z - OptionD(P, 40)) * Scale + OptionD(P, 40);
end;

function SurfBoxFold(V, Edge, Limit: Double): Double; inline;
var
  S, Delta: Double;
begin
  if V > 0 then S := 1
  else if V = 0 then S := 0
  else S := -1;
  Delta := V * S - Edge;
  Delta := Delta + Abs(Delta);
  if Limit > Delta then Limit := Delta;
  Result := V - S * Limit;
end;

procedure NativeSurfBox(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Edge, R, Scale: Double;
begin
  P := It^.PVar;
  Edge := OptionD(P, 40);
  x := SurfBoxFold(x, Edge, OptionD(P, 48));
  y := SurfBoxFold(y, Edge, OptionD(P, 56));
  z := SurfBoxFold(z, Edge, OptionD(P, 64));
  R := Sqr(x) + Sqr(y) + Sqr(z);
  Scale := OptionD(P, 16);
  if R < OptionD(P, 32) then Scale := OptionD(P, 24)
  else if R < 1 then Scale := Scale / R;
  RotateStock(x, y, z, P, 68);
  x := x * Scale + It^.J1;
  y := y * Scale + It^.J2;
  z := z * Scale + It^.J3;
  w := w * Scale;
end;
