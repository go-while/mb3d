// Win64's ArcTan2 treats a negative zero ordinate as positive on the
// negative X axis. FPATAN uses its sign when choosing the folding sector.
function StockAngle(Y, X: Double): Double; inline;
begin
  if (Y = 0) and not IsNaN(X) then
  begin
    if PInt64(@X)^ < 0 then Result := Pi else Result := 0;
    if PInt64(@Y)^ < 0 then Result := -Result;
  end
  else Result := ArcTan2(Y, X);
end;

procedure AddRotateIFS(var x, y, z: Double; P: Pointer); inline;
begin
  x := x + OptionD(P, 16);
  y := y + OptionD(P, 24);
  z := z + OptionD(P, 32);
  RotateStock(x, y, z, P, 36);
end;

procedure ScaleIFS(var x, y, z: Double; It: TPIteration3D; Scale: Double); inline;
begin
  x := x * Scale;
  y := y * Scale;
  z := z * Scale;
  It^.VaryScale := It^.VaryScale * Scale;
end;

function NearestIFS(V: Double): Double; inline;
begin
  // FRNDINT keeps signed zero and has no integer range limit.
  Result := V;
  if Abs(V) < 4503599627370496.0 then
  begin
    Result := Round(V);
    if Result = 0 then Result := V * 0.0;
  end;
end;

procedure SymmetricFoldIFS(var x, y: Double; Angle: Double; P: Pointer);
var
  Order, Sector, SN, CS, NewY: Double;
begin
  Order := OptionI(P, 72);
  Sector := NearestIFS(Angle * PDouble(P)[0] * Order);
  Math.SinCos(Sector / Order * PDouble(P)[1], SN, CS);
  NewY := y * CS + x * SN;
  // The parity check uses a 32-bit FIST, which returns an even value on overflow.
  if not ((Sector >= Low(Integer)) and (Sector <= High(Integer)) and
          Odd(Trunc(Sector))) then NewY := -NewY;
  x := x * CS - y * SN;
  y := NewY;
end;

procedure NativePolyFoldsymIFS(var x, y, z, w: Double; It: TPIteration3D);
begin
  AddRotateIFS(x, y, z, It^.PVar);
  SymmetricFoldIFS(x, y, OptionD(It^.PVar, 80) - StockAngle(y, x), It^.PVar);
end;

procedure NativeApollo2DIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  XYScale, MulZ, R2, Inv, Imag: Double;
begin
  P := It^.PVar;
  XYScale := OptionD(P, 80);
  MulZ := OptionD(P, 32);
  x := x * XYScale + OptionD(P, 16);
  y := y * XYScale;
  SymmetricFoldIFS(x, y, -StockAngle(y, x), P);
  x := x + OptionD(P, 24);
  RotateStock(x, y, z, P, 36);
  z := z * MulZ;
  Imag := -y;
  R2 := Sqr(Imag) + Sqr(x);
  Inv := 1 / (XYScale * (R2 + 1 + (x + x)));
  x := (R2 - 1) * Inv + OptionD(P, 88);
  y := -(Imag + Imag) * Inv;
  It^.VaryScale := It^.VaryScale * Abs(MulZ);
end;

procedure NativeTransformIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
begin
  P := It^.PVar;
  ScaleIFS(x, y, z, It, OptionD(P, 88));
  AddRotateIFS(x, y, z, P);
  if OptionI(P, 72) <> 0 then x := Abs(x);
  if OptionI(P, 76) <> 0 then y := Abs(y);
  if OptionI(P, 80) <> 0 then z := Abs(z);
end;

procedure NativeFernTransform(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;

  procedure RotateFern(var Axis: Double; Offset: PtrUInt);
  var
    SN, CS, NewAxis: Double;
  begin
    SN := OptionS(P, Offset);
    CS := OptionS(P, Offset + 4);
    NewAxis := Axis * CS - x * SN;
    x := x * CS + Axis * SN;
    Axis := NewAxis;
  end;

begin
  P := It^.PVar;
  if -(Abs(y) * OptionS(P, 68) + x) >= OptionS(P, 12) then
  begin
    x := x + OptionS(P, 12);
    ScaleIFS(x, y, z, It, OptionS(P, 16));
    RotateFern(y, 20);
    RotateFern(z, 28);
  end
  else if y >= 0 then
  begin
    x := x + OptionS(P, 64);
    RotateFern(y, 52);
    ScaleIFS(x, y, z, It, OptionS(P, 48));
  end
  else
  begin
    y := -y;
    if y >= 0 then
    begin
      x := x + OptionS(P, 60);
      RotateFern(y, 40);
      ScaleIFS(x, y, z, It, OptionS(P, 36));
    end
    else ExchangeStockAxes(x, y);  // Unordered FTST stores the exchanged pair.
  end;
end;

procedure NativeTilingIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;

  function Tile(V, Offset, Size, Shift: Double): Double;
  var
    U, Cell: Double;
  begin
    U := (V - Offset) / Size;
    // CVTPD2DQ writes the minimum signed integer on invalid conversion.
    if (U >= Low(Integer)) and (U < High(Integer) + 0.5) then Cell := Round(U)
    else Cell := Low(Integer);
    Result := (U - Cell) * Size + Shift;
  end;

  procedure TilePair(var A, B, C: Double);
  begin
    A := Tile(A, OptionD(P, 32), OptionD(P, 48), OptionD(P, 64));
    B := Tile(B, OptionD(P, 24), OptionD(P, 40), OptionD(P, 56));
    C := C - OptionD(P, 16);
  end;

begin
  P := It^.PVar;
  if Odd(OptionI(P, 68)) then TilePair(y, z, x) else TilePair(x, y, z);
end;

procedure NativeAmazingIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Scale, Limit: Double;

  function Fold(V, Edge: Double): Double;
  begin
    Result := Abs(V + Edge) - (Abs(V - Edge) + V);
  end;

begin
  P := It^.PVar;
  // The stock code applies the first fold option to Z and the last to X.
  z := Fold(z, OptionD(P, 76));
  y := Fold(y, OptionD(P, 84));
  x := Fold(x, OptionD(P, 92));
  AddRotateIFS(x, y, z, P);
  Scale := 1 / (Sqr(x) + Sqr(y) + Sqr(z));
  if Scale <= 1 then Exit;
  Limit := OptionD(P, 100);
  if Scale > Limit then Scale := Limit;
  ScaleIFS(x, y, z, It, Scale);
  It^.VaryScale := Abs(It^.VaryScale);
end;

procedure NativeCayley2IFS(var x, y, z, w: Double; It: TPIteration3D);
var
  MulZ, XX, YY, XY, M, Denom: Double;
begin
  AddRotateIFS(x, y, z, It^.PVar);
  MulZ := OptionD(It^.PVar, 76);
  z := z * MulZ;
  It^.VaryScale := Abs(MulZ) * It^.VaryScale;
  XX := Sqr(x);
  YY := Sqr(y);
  M := Sqr(YY) + (2 * (YY * XX) + Sqr(XX));
  XY := y * x;
  Denom := M + 4 * XY + 1;
  x := (M - 1) / Denom;
  y := 2 * (YY - XX) / Denom;
end;

procedure NativeFoldingHexIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  K: PDouble;
  Grid: Double;

  function FoldCell(V, Step: Double): Double;
  var
    N: Double;
  begin
    V := Abs(V - Step);
    N := NearestIFS(V / Step * K[0] - K[0]);
    Result := Abs(-((N + N + 1) * Step) + V);
  end;

  procedure Reflect;
  var
    D: Double;
  begin
    D := x * K[2] + y * K[3] + K[4];
    D := D - Abs(D);
    x := -(D * K[2]) + x;
    y := -(D * K[3]) + y;
  end;

begin
  K := PDouble(It^.PVar);
  Grid := OptionD(It^.PVar, 16);
  x := FoldCell(x, Grid);
  y := FoldCell(y, Grid * K[1]);
  Reflect;
  x := Abs(x);
  y := Abs(y);
  Reflect;
end;

procedure NativeTotoricalIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Radial, Radius, A1, A2, Fold: Double;

  function FoldAngle(A: Double): Double;
  var
    Period, D: Double;
  begin
    if (Fold = 0) or IsNaN(Fold) then Exit(A);
    Period := 4 * Fold;
    D := A - NearestIFS(A / Period) * Period;
    Result := -D + (Abs(D + Fold) - Abs(D - Fold));
  end;

begin
  P := It^.PVar;
  Radial := Sqrt(Sqr(z) + Sqr(y)) - OptionD(P, 16);
  Radius := Sqrt(Sqr(Radial) + Sqr(x));
  A2 := Abs(StockAngle(Radial, -x) - PDouble(P)[0]);
  A1 := Abs(StockAngle(y, z));
  if OptionI(P, 68) <> 0 then
  begin
    A1 := A1 * PDouble(P)[1];
    A2 := A2 * PDouble(P)[1];
  end;
  Fold := OptionD(P, 76);
  x := FoldAngle(A1 * OptionD(P, 24) - OptionD(P, 32));
  y := FoldAngle(A2 * OptionD(P, 40) - OptionD(P, 48));
  z := Radius * OptionD(P, 56) - OptionD(P, 64);
end;
