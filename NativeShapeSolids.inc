procedure FinishSolidIFS(It: TPIteration3D; const Pt: TStockShape;
  D: Extended); inline;
begin
  if not Pt.Apply then D := D / Pt.Scale;
  It^.Rout := D;
end;

procedure NativeBoardIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  A, B, Inv, CheckScale, Checker, Color, Iteration, D: Extended;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  RotateStock(Pt.X, Pt.Y, Pt.Z, P, 80);
  A := Pt.X;
  B := Pt.Y;
  case OptionI(P, 116) of
    1: begin
         Inv := 1 / (Sqr(A) + Sqr(B));
         Pt.X := Inv * A;
         Pt.Y := Inv * B;
       end;
    2: begin
         Inv := 1 / (Sqr(A) + Sqr(B + 1));
         Pt.X := (Sqr(A) + Sqr(B) - 1) * Inv;
         Pt.Y := -(A + A) * Inv;
       end;
    3: begin
         Inv := 1 / Math.Log2(Sqr(A) + Sqr(B));
         Pt.X := Inv * A;
         Pt.Y := Inv * B;
       end;
    4: begin
         Pt.X := Sqrt(Sqr(A) + Sqr(B));
         Pt.Y := StockAngle(B, A);
       end;
  end;
  CheckScale := OptionD(P, 72);
  Checker := Sin(Pt.X * CheckScale) * Sin(Pt.Y * CheckScale);
  if Checker >= 0 then Color := OptionD(P, 132) else Color := OptionD(P, 124);
  Iteration := It^.ItResultI;
  It^.Dfree1 := Color + Iteration * OptionD(P, 140);
  D := Checker * PDouble(P)[0] / CheckScale;
  A := -Pt.Z;
  B := A + OptionD(P, 16);
  if not (B >= D) then D := B;
  if A >= D then D := A;
  FinishSolidIFS(It, Pt, D);
end;

procedure NativeColumnsIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  N, I: Integer;
  Difference, Sum, Folded, Across: Double;
  A, B, Shift, Spacing, Barrel, Height, D: Extended;
  UseBarrel: Boolean;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 48, 72, 112);
  A := Abs(Pt.X);
  B := Abs(Pt.Y);
  Difference := A - B - OptionD(P, 92);
  Sum := A + B - OptionD(P, 100);
  A := -Abs(Difference);
  B := Sum;
  Shift := OptionD(P, 108);
  Folded := (-(B + A) - Shift) * PDouble(P)[0];
  Across := (A - B - Shift) * PDouble(P)[0];

  A := Folded;
  B := Across;
  Spacing := OptionD(P, 24);
  N := OptionI(P, 84);
  // The binary skips the fold loop for an out-of-range count.
  if (A >= 0) and (N >= 2) and (N <= 1000) then
    for I := 2 to N do A := Abs(Spacing - Abs(Spacing - A));

  // These two style switches use the sign bits, including negative zero.
  Barrel := OptionD(P, 80);
  UseBarrel := OptionI(P, 76) < 0;
  if not UseBarrel then B := Barrel - Abs(Barrel - B);
  if OptionI(P, 12) < 0 then
  begin
    D := Abs(A);
    if Abs(B) >= D then D := Abs(B);
    D := D + OptionD(P, 16);
    if UseBarrel then D := D + Pt.Z * (Barrel + Spacing);
  end
  else
  begin
    D := Sqrt(Sqr(A) + Sqr(B)) - OptionD(P, 16);
    if UseBarrel then D := D - Sqr(Extended(Pt.Z)) * (Barrel + Spacing);
  end;
  Height := Abs(Extended(Pt.Z)) - OptionD(P, 32);
  if Height >= D then D := Height;
  FinishSolidIFS(It, Pt, D);
end;

procedure NativeCommaIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  Signs: Integer;
  TubeRadius: Double;
  A, A2, R, R3, D, Sphere: Extended;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  if OptionI(P, 96) <> 0 then ExchangeStockAxes(Pt.X, Pt.Z);
  if OptionI(P, 100) <> 0 then ExchangeStockAxes(Pt.Y, Pt.Z);
  Signs := OptionI(P, 104);
  if (Signs and 1) = 0 then Pt.X := -Pt.X;
  if (Signs and 2) = 0 then Pt.Y := -Pt.Y;
  if (Signs and 4) = 0 then Pt.Z := -Pt.Z;

  R := Sqrt(Sqr(Extended(Pt.X)) + Sqr(Extended(Pt.Y)));
  A := StockAngle(Extended(Pt.Y), Extended(Pt.X)) * PDouble(P)[0];
  A2 := Sqr(A);
  TubeRadius := (A + (A2 - A2 * A)) * OptionD(P, 16) + OptionD(P, 72);
  R3 := OptionD(P, 84);
  D := Sqrt(Sqr(R - R3) + Sqr(Extended(Pt.Z))) - TubeRadius;
  Sphere := Sqrt(Sqr(Pt.X + R3) + Sqr(Extended(Pt.Y)) + Sqr(Extended(Pt.Z)))
          - OptionD(P, 92);
  if not (Sphere >= D) then D := Sphere;
  FinishSolidIFS(It, Pt, D);
end;

procedure NativeCubeTubeIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  Axis, SideY, SideZ: Double;
  DY, DZ, Tube, Sphere: Extended;

  procedure RotateTube(var Side: Double; AngleAt: PtrUInt);
  var
    SN, CS: Extended;
    NewSide: Double;
  begin
    SN := OptionD(P, AngleAt);
    CS := OptionD(P, AngleAt + 8);
    NewSide := Axis * SN + Side * CS;
    Axis := Axis * CS - Side * SN;
    Side := NewSide;
  end;

begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 48, 72, 108);
  // The stock stack starts in Y,Z,X order. SideY ends up largest.
  Axis := Abs(Pt.Y);
  SideY := Abs(Pt.Z);
  SideZ := Abs(Pt.X);
  if not (SideZ > SideY) then ExchangeStockAxes(SideZ, SideY);
  if not (SideZ > Axis) then ExchangeStockAxes(SideZ, Axis);
  ExchangeStockAxes(SideZ, SideY);
  if not (SideZ > Axis) then ExchangeStockAxes(SideZ, Axis);
  RotateTube(SideZ, 80);
  RotateTube(SideY, 96);
  DY := Extended(SideY) - OptionD(P, 24);
  DZ := Extended(SideZ) - OptionD(P, 32);
  Tube := Sqrt(Sqr(DY) + Sqr(DZ)) - OptionD(P, 16);
  // The sphere reloads both side offsets from Double temporaries.
  SideY := DY;
  SideZ := DZ;
  Sphere := Sqrt(Sqr(Abs(Extended(Axis)) - OptionD(P, 116))
          + Sqr(Extended(SideY)) + Sqr(Extended(SideZ))) - OptionD(P, 124);
  if Sphere > Tube then
  begin
    It^.Dfree1 := OptionD(P, 132);
    FinishSolidIFS(It, Pt, Tube);
  end
  else
  begin
    It^.Dfree1 := OptionD(P, 140);
    FinishSolidIFS(It, Pt, Sphere);
  end;
end;

procedure NativeSphCageIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  K: PDouble;
  Pt: TStockShape;
  Count, I: Integer;
  Step, Height, OffsetZ, SN, CS, Previous: Double;
  Radius, Wire, Meridians, Angle, Sector, SinAngle, CosAngle: Extended;
  Along, Across, R, XY, D: Extended;
begin
  P := It^.PVar;
  K := PDouble(P);
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  Count := Max(2, Min(1000, OptionI(P, 80)));
  Radius := OptionD(P, 16);
  Wire := OptionD(P, 72);
  Step := Radius / Count * K[3];
  Height := -Radius;

  Meridians := OptionI(P, 84);
  // With zero meridians the stock sector is 0/0. Its unordered distance
  // wins every subsequent comparison with the parallel rings.
  if Meridians = 0 then
  begin
    It^.Rout := NaN;
    Exit;
  end;
  Angle := K[2] - StockAngle(Extended(Pt.X), Extended(Pt.Y));
  Sector := NearestIFS(Angle * K[0] * Meridians);
  Math.SinCos(Sector / Meridians * K[1], SinAngle, CosAngle);
  SN := SinAngle;
  CS := CosAngle;
  Along := Extended(Pt.X) * CS + Extended(Pt.Y) * SN;
  Across := Extended(Pt.X) * SN - Extended(Pt.Y) * CS;
  R := Sqrt(Sqr(Along) + Sqr(Extended(Pt.Z))) - Radius;
  D := Sqrt(Sqr(R) + Sqr(Across)) - Wire;

  XY := Sqrt(Sqr(Extended(Pt.X)) + Sqr(Extended(Pt.Y)));
  OffsetZ := Abs(Extended(Pt.Z)) - Radius;
  for I := 1 to Count div 2 do
  begin
    // Each pass compares against the previous distance rounded to Double.
    Previous := D;
    OffsetZ := Step + OffsetZ;
    Height := Step + Height;
    R := XY - Sqrt(Sqr(Radius) - Sqr(Extended(Height)));
    D := Sqrt(Sqr(R) + Sqr(Extended(OffsetZ))) - Wire;
    if not (Previous >= D) then D := Previous;
  end;
  FinishSolidIFS(It, Pt, D);
end;
