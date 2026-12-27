type
  TStockShape = record
    X, Y, Z, Scale: Double;
    Apply: Boolean;
  end;

// Each shape measures the transformed point. Only Apply advances the orbit.
function StockShapePoint(var x, y, z: Double; It: TPIteration3D;
  ScaleAt, AddXAt, ApplyAt: PtrUInt): TStockShape; inline;
var
  P: Pointer;
begin
  P := It^.PVar;
  Result.Scale := OptionD(P, ScaleAt);
  Result.X := x * Result.Scale + OptionD(P, AddXAt);
  Result.Y := y * Result.Scale + OptionD(P, AddXAt - 8);
  Result.Z := z * Result.Scale + OptionD(P, AddXAt - 16);
  Result.Apply := OptionI(P, ApplyAt) <> 0;
  if Result.Apply then
  begin
    x := Result.X;
    y := Result.Y;
    z := Result.Z;
    It^.VaryScale := It^.VaryScale * Result.Scale;
  end;
end;

// SSE MAXSD returns its second operand on ties and unordered comparisons.
function ShapeMax(A, B: Double): Double; inline;
begin
  if A > B then Result := A else Result := B;
end;

procedure FinishColoredShape(It: TPIteration3D; const Pt: TStockShape;
  D, x, y, z: Double; TrapAt: PtrUInt); inline;
var
  P: Pointer;
  V: Extended;
begin
  if not Pt.Apply then D := D / Pt.Scale;
  It^.Rout := D;
  // The trap reads the orbit, so local edits to Pt never affect the color.
  P := It^.PVar;
  case OptionI(P, TrapAt) and 3 of
    1: V := x;
    2: V := y;
    3: V := z;
  else
    V := ExtIteration(It)^.RStopD;
  end;
  It^.Dfree1 := V * OptionS(P, TrapAt + 8) + OptionS(P, TrapAt + 4);
end;

procedure NativeSphereIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  SX, SY, SZ, R, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 100);
  SX := OptionD(P, 96);
  SY := OptionD(P, 88);
  SZ := OptionD(P, 80);
  R := Sqrt(Sqr(Pt.Z * SZ) + Sqr(Pt.X * SX) + Sqr(Pt.Y * SY));
  D := ShapeMax(R - OptionD(P, 16), OptionD(P, 120) - R);
  D := D / ShapeMax(ShapeMax(Abs(SZ), Abs(SX)), Abs(SY));
  FinishColoredShape(It, Pt, D, x, y, z, 104);
end;

procedure NativeBoxIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  SN, CS: Extended;
  A, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 48, 80, 96);
  // The stock twist tests the Single's bits and exchanges the rotated axes.
  if OptionI(P, 92) <> 0 then
  begin
    Math.SinCos(Extended(Pt.Z) * OptionS(P, 92), SN, CS);
    A := Pt.X * SN + Pt.Y * CS;
    Pt.Y := Pt.X * CS - Pt.Y * SN;
    Pt.X := A;
  end;
  D := ShapeMax(Abs(Pt.Z) - OptionD(P, 16),
    Abs(Pt.X) - OptionD(P, 32) - Pt.Z * OptionD(P, 88));
  D := ShapeMax(D, Abs(Pt.Y) - OptionD(P, 24));
  FinishColoredShape(It, Pt, D, x, y, z, 100);
end;

procedure NativeRoundedBox(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  Border, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 48, 80, 100);
  Border := OptionD(P, 96);
  Pt.X := ShapeMax(Abs(Pt.X) - OptionD(P, 32) + Border, 0);
  Pt.Y := ShapeMax(Abs(Pt.Y) - OptionD(P, 24) + Border, 0);
  Pt.Z := ShapeMax(Abs(Pt.Z) - OptionD(P, 16) + Border, 0);
  D := Sqrt(Sqr(Pt.Z) + Sqr(Pt.X) + Sqr(Pt.Y)) - Border;
  FinishColoredShape(It, Pt, D, x, y, z, 104);
end;

procedure NativeCylinderIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  HalfWidth, Axial, Barrel, Tip, R, OuterD, InnerD, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 48, 72, 92);
  HalfWidth := OptionD(P, 32);
  Axial := Abs(Pt.X);
  if Axial < HalfWidth then Barrel := Axial else Barrel := HalfWidth;
  Barrel := Sqr(Barrel) * OptionD(P, 80);
  Tip := Pt.X * OptionD(P, 88);
  R := Sqrt(Sqr(Pt.Y) + Sqr(Pt.Z));
  InnerD := OptionD(P, 112) - R - Barrel - Tip;
  OuterD := R - OptionD(P, 16) + Barrel + Tip;
  D := ShapeMax(ShapeMax(OuterD, InnerD), Axial - HalfWidth);
  FinishColoredShape(It, Pt, D, x, y, z, 96);
end;

procedure NativePiriformIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  Curve: Integer;
  SavedPower, Limit: Double;
  U, A, B, D: Extended;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  if OptionI(P, 92) <> 0 then ExchangeStockAxes(Pt.X, Pt.Z);
  if OptionI(P, 96) <> 0 then Pt.X := Abs(Pt.X) else Pt.X := -Pt.X;

  Curve := OptionI(P, 80);
  U := Sqr(Extended(Pt.X));
  if Curve = 0 then U := U * Pt.X;
  if Curve <> 2 then U := U * Pt.X;
  // The second radical reloads the power rounded to a Double.
  SavedPower := U;
  A := U * Pt.X + Sqr(Extended(Pt.Y)) + Sqr(Extended(Pt.Z)) + OptionD(P, 72);
  B := Extended(SavedPower) + OptionD(P, 16);
  D := Sqrt((A + Abs(A)) * 0.5) - Sqrt((B + Abs(B)) * 0.5);
  // The binary takes the larger distance at a positive limit.
  Limit := OptionD(P, 88);
  if Limit > 0 then
  begin
    A := Abs(Extended(Pt.X)) - Limit;
    if A >= D then D := A;
  end;
  if not Pt.Apply then D := D / Pt.Scale;
  It^.Rout := D;
end;

function TorusLength(A, B: Extended; Boxy: Integer): Extended; inline;
begin
  if Boxy = 0 then Result := Sqrt(Sqr(A) + Sqr(B))
  else if Abs(B) >= Abs(A) then Result := Abs(B)
  else Result := Abs(A);
end;

procedure StockTorus(var x, y, z: Double; It: TPIteration3D; Elliptic: Boolean);
var
  P: Pointer;
  Pt: TStockShape;
  D, Iteration: Extended;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  if not Elliptic then Pt.X := Extended(Pt.X) * OptionD(P, 92);
  D := TorusLength(Pt.X, Pt.Y, OptionI(P, 80)) - OptionD(P, 16);
  D := TorusLength(D, Pt.Z, OptionI(P, 84)) - OptionD(P, 72);
  if Elliptic then D := D + Extended(Pt.X) * OptionD(P, 92);
  if not Pt.Apply then D := D / Pt.Scale;
  It^.Rout := D;
  if not Elliptic then
  begin
    Iteration := It^.ItResultI;
    It^.Dfree1 := Abs(OptionD(P, 108) + Iteration * OptionD(P, 100));
  end;
end;

procedure NativeTorusIFS(var x, y, z, w: Double; It: TPIteration3D);
begin
  StockTorus(x, y, z, It, False);
end;

procedure NativeTorusEllipIFS(var x, y, z, w: Double; It: TPIteration3D);
begin
  StockTorus(x, y, z, It, True);
end;
