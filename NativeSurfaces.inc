// FISTP returns the indefinite integer for non-finite or out-of-range values.
function ShapeSector(A: Double): Integer; inline;
begin
  if (A >= Low(Integer) - 0.5) and (A < High(Integer) + 0.5) then Result := Round(A)
  else Result := Low(Integer);
end;

// The stock FCOM and carry branch keep the incoming value when either
// operand is unordered. On equality they keep the previous one.
function SurfaceMin(Incoming, Previous: Double): Double; inline;
begin
  if IsNaN(Incoming) or IsNaN(Previous) or (Incoming < Previous) then
    Result := Incoming
  else Result := Previous;
end;

function ShapeAngle(const Pt: TStockShape; Turn: Double): Double; inline;
var
  SN, CS: Double;
begin
  SinCosD(Turn, SN, CS);
  Result := StockAngle(Pt.X * SN - Pt.Y * CS, Pt.X * CS + Pt.Y * SN);
end;

// Slices and gears measure angles in half-degree units. Keep the two
// divisions separate so a zero width follows the original arithmetic.
function SectorDistance(P: Pointer; Angle, Period, Width: Double): Double; inline;
begin
  Angle := Angle / Period;
  Angle := Abs((Angle - NearestIFS(Angle)) * Period);
  Result := -((Angle / Width - 1) * Width * PDouble(P)[1]);
end;

function SliceDistance(P: Pointer; Angle: Double): Double; inline;
begin
  Result := SectorDistance(P, Angle, OptionD(P, 84), OptionD(P, 16));
end;

function SkipThirdEdge(A: Double): Boolean; inline;
begin
  // The original uses 32-bit unsigned division after adding the bias.
  Result := ((Int64(ShapeSector(A + 0.5)) + 4096) and $FFFFFFFF) mod 3 = 0;
end;

function HexFold(A, Step: Double): Double; inline;
var
  Cell: Double;
begin
  A := Abs(A - Step);
  Cell := NearestIFS(A / Step * 0.5 - 0.5);
  Result := Abs(A - (Cell + Cell + 1) * Step);
end;

function HexLine(P: Pointer; X, Y: Double): Double;
var
  K: PDouble;
  D: Double;
  I: Integer;
begin
  K := P;
  X := HexFold(X, OptionD(P, 72));
  Y := HexFold(Y, OptionD(P, 72) * K[1]);
  for I := 1 to 2 do
  begin
    D := X * K[2] + Y * K[3] + K[4];
    D := D - Abs(D);
    X := X - D * K[2];
    if I = 1 then X := Abs(X);
    Y := Abs(Y - D * K[3]);
  end;
  Result := X * OptionS(P, 116) + Y * OptionS(P, 120) + OptionD(P, 128);
end;

function HexSegment(A, B, Period, Shift, Width: Double): Double; inline;
var
  N: Integer;
begin
  A := Abs(A);
  N := ShapeSector(A);
  B := Abs(N * Shift + B);
  B := Abs(B - NearestIFS(B / Period) * Period) + Width;
  Result := ShapeMax(Abs(A - N), B);
end;

procedure AccumulateSigned(V: Double; var A, B: Double); inline;
begin
  if V < 0 then B := B - V else A := A + V;
end;

// Both NewMenger shapes use truncating remainders for negative coordinates.
function MengerCell(C, Period, Scale, Center: Double): Double; inline;
begin
  Result := Math.FMod(C * Period * Scale, Period) - Center;
end;

function MengerTube(A, B, C, Offset, Linear, Quad: Double): Double; inline;
begin
  Result := Sqrt(Sqr(A) + Sqr(B)) - Quad * C * C - Linear * Abs(C) - Offset;
end;

procedure MeasureNewMenger(var x, y, z: Double; It: TPIteration3D; Tubes: Boolean);
var
  P: Pointer;
  Pt: TStockShape;
  I, Count: Integer;
  D, Scale, Half, Period, Center, DX, DY, DZ, A, B, C, U, V, W, H: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  Count := OptionI(P, 104) and 31;
  if Count = 0 then Count := 1;
  Half := PDouble(P)[0];
  Period := OptionD(P, 72);
  Center := OptionD(P, 148);
  DX := OptionD(P, 84);
  DY := OptionD(P, 92);
  DZ := OptionD(P, 100);
  Pt.X := Pt.X * Half + Half;
  Pt.Y := Pt.Y * Half + Half;
  Pt.Z := Pt.Z * Half + Half;
  D := ShapeMax(ShapeMax(Abs(Pt.Z - Half) - Half, Abs(Pt.Y - Half) - Half),
    Abs(Pt.X - Half) - Half);
  Scale := 1;
  for I := 1 to Count do
  begin
    A := MengerCell(Pt.X, Period, Scale, Center);
    B := MengerCell(Pt.Y, Period, Scale, Center);
    C := MengerCell(Pt.Z, Period, Scale, Center);
    if not Tubes then
    begin
      A := Half - Abs(A) + DX;
      B := Half - Abs(B) + DY;
      C := Half - Abs(C) + DZ;
    end;
    RotateStock(A, B, C, P, 108);
    if Tubes then
    begin
      U := MengerTube(A, B, C, DX, DY, DZ);
      V := MengerTube(A, C, B, DX, DY, DZ);
      W := MengerTube(C, B, A, DX, DY, DZ);
      H := -(Min(Min(U, V), W) / (1 + Abs(DZ) + Abs(DY)) / Scale);
    end
    else
    begin
      U := ShapeMax(B, A);
      V := ShapeMax(C, A);
      W := ShapeMax(C, B);
      H := Min(Min(U, V), W) / Scale;
    end;
    D := ShapeMax(D, H);
    Scale := OptionD(P, 16) * Scale;
  end;
  FinishSolidIFS(It, Pt, D);
end;

procedure MeasureGnarly(var x, y, z: Double; It: TPIteration3D; Third: Boolean);
var
  P: Pointer;
  K: PDouble;
  Pt: TStockShape;
  Flip: Boolean;
  I, Count: Integer;
  Limit, Height, U, V, NextU, A, B, Alpha, Beta, StepX, StepY, Color, Trap, D: Double;
begin
  P := It^.PVar;
  K := P;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  Flip := Odd(OptionI(P, 84));
  Height := OptionD(P, 72);
  Limit := (Abs(Height) + K[1]) * K[0] + ExtIteration(It)^.Rold;
  // As in Gnarly2, only the unflipped shortcut reads a coordinate.
  if not Flip and not (Limit >= Abs(Pt.Z)) then
  begin
    FinishSolidIFS(It, Pt, -Pt.Z);
    Exit;
  end;
  if Flip then ExchangeStockAxes(Pt.X, Pt.Z);
  Beta := OptionD(P, 16);
  Alpha := OptionD(P, 92);
  StepX := OptionD(P, 100);
  StepY := OptionD(P, 108);
  Count := Max(1, OptionI(P, 80));
  U := Pt.X;
  V := Pt.Y;
  for I := 1 to Count do
  begin
    A := Sin(U * Beta) + U;
    B := Sin((Sin(V * Beta) + V) * Alpha);
    if Third then
    begin
      A := -Sin(U * Sqrt(Abs(U)) - Sin(A) * Alpha);
      B := Sin(B + V * Sqrt(Abs(V)));
    end
    else
    begin
      A := Sin(Sin(A * Alpha) + U);
      B := Sin(B + V);
    end;
    // The original exchanges the coordinates on every step.
    NextU := A * StepX + V;
    V := B * StepY + U;
    U := NextU;
  end;
  D := Sqrt(Sqr(U) + Sqr(V)) - Sqrt(Sqr(Pt.Y) + Sqr(Pt.X));
  Color := OptionD(P, 116);
  Trap := D;
  if Color <= 0 then Trap := Sqrt(Abs((Trap + 1) + 1));
  It^.Dfree1 := Abs(Trap * Color);
  FinishSolidIFS(It, Pt, D * Height - Pt.Z);
end;

procedure NativeQCylIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  R, H, Limit, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  R := Sqrt(Sqr(Pt.X) + Sqr(Pt.Y));
  H := Abs(Pt.Z);
  Limit := H - OptionD(P, 84);
  D := R * H + (R - 1) * OptionD(P, 16) - OptionD(P, 72);
  D := D + (Limit + Abs(Limit));
  FinishSolidIFS(It, Pt, D);
end;

procedure NativewavespIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  A, B, C, Exponent, Turns, Height, Scale, D: Double;
  UseLog, ApplyScale: Integer;
  TargetCW, SavedCW: Word;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  A := Pt.X;
  B := Pt.Y;
  C := Pt.Z;
  Exponent := OptionD(P, 84);
  UseLog := OptionI(P, 88);
  Turns := OptionD(P, 16);
  Height := OptionD(P, 72);
  Scale := Pt.Scale;
  ApplyScale := Ord(Pt.Apply);
  // Preserve the FPREM and F2XM1 split and keep the angle in x87
  // registers until FSIN. A scalar Sin can reduce large angles where
  // the original single-result instruction leaves its operand intact.
  {$push}
  {$asmmode intel}
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    fld A; fmul st(0),st(0)
    fld B; fmul st(0),st(0)
    faddp st(1),st(0)
    fld Exponent; fxch st(1); fabs; fyl2x
    cmp UseLog,0
    jne @@angle
    fld1; fld st(1); fprem; f2xm1
    faddp st(1),st(0); fscale; fxch st(1); fstp st(0)
  @@angle:
    fld B; fld A; fpatan; fmul Turns
    faddp st(1),st(0); fsin; fabs; fmul Height; fadd C; fchs
    // The height can exceed Double range before the scale is removed.
    cmp ApplyScale,0; jne @@storeDistance
    fdiv Scale
  @@storeDistance:
    fstp D; fnclex; fldcw SavedCW
  end;
  {$pop}
  It^.Rout := D;
end;

procedure NativewaveIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  A, B, Frequency, Amplitude, Phase, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  A := Pt.X;
  B := Pt.Z;
  if Odd(OptionI(P, 84)) then
  begin
    A := Pt.Z;
    B := Pt.X;
  end;
  Frequency := OptionD(P, 16);
  Amplitude := OptionD(P, 72);
  if OptionI(P, 80) <> 0 then
  begin
    Phase := Sqrt(Sqr(A) + Sqr(Pt.Y)) * Frequency;
    if OptionI(P, 88) <> 0 then Amplitude := Amplitude / (1 + Phase);
    D := Cos(Phase);
  end
  else D := Cos(A * Frequency) + Cos(Pt.Y * Frequency);
  D := D * Amplitude - B;
  FinishSolidIFS(It, Pt, D);
end;

procedure NativesliceIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  Thickness, Cut, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  Cut := SliceDistance(P, StockAngle(Pt.Y, Pt.X) * PDouble(P)[0]);
  Thickness := OptionD(P, 92);
  D := Sqrt(Sqr(Pt.X) + Sqr(Pt.Y) + Sqr(Pt.Z)) - OptionD(P, 72);
  D := ShapeMax(Abs(D + Thickness) - Thickness, Cut);
  FinishSolidIFS(It, Pt, D);
end;

procedure NativeScarabIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  A, B, R, Size, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  A := Sqr(Pt.X);
  B := Sqr(Pt.Y) + Sqr(Pt.Z);
  R := A + B;
  Size := Abs(OptionD(P, 72));
  D := R * Sqr(R + OptionD(P, 16) * Pt.X) + A * B * Sqr(Size);
  D := Sqrt(Sqrt(D)) - Sqrt(Sqrt(Sqr(A) + Sqr(B)) * Size);
  FinishSolidIFS(It, Pt, D);
end;

procedure NativeDecoCubeIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  A, B, C, R, Offset, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  A := Sqr(Pt.X);
  B := Sqr(Pt.Y);
  C := Sqr(Pt.Z);
  R := OptionD(P, 16);
  Offset := OptionD(P, 72);
  D := (Sqr(A + C - R) + Sqr(B - Offset)) *
       (Sqr(C + B - R) + Sqr(A - Offset));
  D := (Sqr(A + B - R) + Sqr(C - Offset)) * D;
  D := Sqrt(Sqrt(D)) - OptionD(P, 84);
  if D > PDouble(P)[0] then D := Sqrt(A + B + C);
  FinishSolidIFS(It, Pt, D);
end;

procedure NativeQuadricsIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  A, B, Limit, Box, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  A := Pt.X;
  B := Pt.Z;
  if OptionI(P, 100) <> 0 then
  begin
    A := Pt.Z;
    B := Pt.X;
  end;
  D := Sqr(B) + (Sqr(Pt.Y) + Sqr(A) * OptionD(P, 84));
  D := Sqrt(Abs(D - OptionD(P, 92))) - OptionD(P, 72);
  Limit := OptionD(P, 16);
  if OptionI(P, 96) = 0 then A := Abs(A) - Limit;
  Box := ShapeMax(Abs(Pt.Y) - Limit, A);
  Box := ShapeMax(Abs(B) - Limit, Box);
  D := ShapeMax(Box, D);
  FinishSolidIFS(It, Pt, D);
end;

procedure NativePenNgonIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  A, Twist, Sector, R, U, V, D: Double;
  Order: Integer;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  A := StockAngle(Pt.X, Pt.Y);
  Twist := A * PDouble(P)[3] * OptionI(P, 84) + OptionD(P, 92);
  Order := OptionI(P, 80);
  Sector := NearestIFS((PDouble(P)[2] - A) * PDouble(P)[0] * Order);
  Sector := Sector / Order * PDouble(P)[1];
  R := Abs(Pt.X * Cos(Sector) + Pt.Y * Sin(Sector)) - OptionD(P, 16);
  U := R * Sin(Twist) - Pt.Z * Cos(Twist);
  V := R * Cos(Twist) + Pt.Z * Sin(Twist);
  D := ShapeMax(Abs(V), Abs(U)) - OptionD(P, 72);
  FinishSolidIFS(It, Pt, D);
end;

procedure NativeRiemSqrtIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  R, A, Limit, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  R := Sqrt(Sqrt(Sqr(Pt.X) + Sqr(Pt.Y)));
  A := StockAngle(Pt.Y, Pt.X) * OptionI(P, 80) + OptionD(P, 72) * PDouble(P)[1];
  A := A * PDouble(P)[0] + R * OptionD(P, 96);
  // Negate the smaller branch after comparison to keep the sign at zero.
  A := R * Abs(Cos(A)) * OptionD(P, 88);
  D := A + Pt.Z;
  D := SurfaceMin(A - Pt.Z, D);
  D := -D;
  Limit := OptionD(P, 16);
  D := ShapeMax(Abs(Pt.X) - Limit, D);
  D := ShapeMax(Abs(Pt.Y) - Limit, D);
  FinishSolidIFS(It, Pt, D);
end;

procedure NativeKleinBagelIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  A, R, U, V, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  A := StockAngle(Pt.X, Pt.Y) * OptionI(P, 84) * PDouble(P)[0];
  Pt.X := Pt.X * OptionD(P, 92);
  if OptionI(P, 80) = 0 then R := Sqrt(Sqr(Pt.X) + Sqr(Pt.Y))
  else R := ShapeMax(Abs(Pt.Y), Abs(Pt.X));
  R := R - OptionD(P, 16);
  U := R * Sin(A) - Pt.Z * Cos(A);
  V := Sqr(R * Cos(A) + Pt.Z * Sin(A));
  D := Sqrt(Abs((Sqr(V) - V) + Sqr(U))) * PDouble(P)[0] - OptionD(P, 72);
  FinishSolidIFS(It, Pt, D);
end;

procedure NativetoupieIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  R, Limit, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  RotateStock(Pt.X, Pt.Y, Pt.Z, P, 80);
  R := Sqrt(Sqr(Pt.X) + Sqr(Pt.Y));
  Limit := OptionD(P, 72);
  D := Sqrt(R) * Limit - (OptionD(P, 16) - Abs(Pt.Z));
  D := ShapeMax(R - Limit - Limit - Limit, D);
  D := ShapeMax(Abs(Pt.Z) - Limit - Limit - Limit, D);
  FinishSolidIFS(It, Pt, D);
end;

procedure NativegumdropIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  A, B, Gum, Drop, Scale, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  RotateStock(Pt.X, Pt.Y, Pt.Z, P, 80);
  A := Sqr(Pt.X);
  B := Sqr(Pt.Z) + Sqr(Pt.Y);
  Gum := Abs(OptionD(P, 16));
  Drop := Abs(OptionD(P, 72));
  Scale := 1 / (1 + (Gum + Drop));
  D := (Sqr(B) + Sqr(A) + (Gum * (B * A) + Gum)) * Scale;
  D := (Sqrt(Sqrt(D)) - Sqrt(Sqrt((B + A) * Drop * Scale))) * PDouble(P)[0];
  FinishSolidIFS(It, Pt, D);
end;

procedure NativegyroidIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  A, B, C, Density, Limit, D, SA, CA, SB, CB, SC, CC: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  RotateStock(Pt.X, Pt.Y, Pt.Z, P, 80);
  Density := OptionD(P, 72);
  A := Pt.X * Density;
  B := Pt.Y * Density;
  C := Pt.Z * Density;
  SinCosD(A, SA, CA);
  SinCosD(B, SB, CB);
  SinCosD(C, SC, CC);
  D := CA * SB;
  A := SA * CC;
  B := CB * SC;
  It^.Dfree1 := Abs((D - A - B) * OptionD(P, 120));
  D := D + A + B;
  Limit := ShapeMax(Abs(Pt.X), ShapeMax(Abs(Pt.Y), Abs(Pt.Z))) - OptionD(P, 16);
  D := ShapeMax(Limit, D) / Density;
  FinishSolidIFS(It, Pt, D);
end;

procedure NativeMitreIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  R2, A, B, Limit, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  RotateStock(Pt.X, Pt.Y, Pt.Z, P, 80);
  R2 := Sqr(Pt.X) + (Sqr(Pt.Y) + Sqr(Pt.Z));
  A := R2 * OptionD(P, 72) * Pt.X * Pt.X;
  B := (OptionD(P, 16) - (Sqr(Pt.Y) + Sqr(Pt.Z))) * Pt.Y * Pt.Y;
  if B < 0 then
  begin
    A := A - B;
    B := 0;
  end;
  D := Sqrt(Sqrt(A)) - Sqrt(Sqrt(B));
  Limit := Sqrt(R2) - OptionD(P, 16);
  D := (D + 4 * (Limit + Abs(Limit))) * PDouble(P)[0];
  FinishSolidIFS(It, Pt, D);
end;

procedure NativeDevilIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  A, B, C, U, V, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  RotateStock(Pt.X, Pt.Y, Pt.Z, P, 80);
  A := Sqr(Pt.X);
  B := Sqr(Pt.Y);
  C := Sqr(Pt.Z);
  U := Sqr(A) + A * C + A * C + B * PDouble(P)[1] + Sqr(C);
  V := A * PDouble(P)[0] + Sqr(B);
  D := (Sqrt(Sqrt(U)) - Sqrt(Sqrt(V))) * PDouble(P)[2];
  D := ShapeMax(Sqrt(A + (B + C)) - OptionD(P, 16), D);
  FinishSolidIFS(It, Pt, D);
end;

procedure NativeCitrusIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  A, B, H, Limit, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  RotateStock(Pt.X, Pt.Y, Pt.Z, P, 80);
  H := OptionD(P, 72);
  A := (Sqr(Pt.Z) + Sqr(Pt.Y)) * H;
  B := Pt.X - OptionD(P, 16);
  B := Sqr(B) * B * Pt.X * Pt.X * Pt.X;
  if B < 0 then B := -B
  else
  begin
    A := A + B;
    B := 0;
  end;
  D := Sqrt(Sqrt(A)) - Sqrt(Sqrt(B));
  Limit := Sqrt(Sqr(Pt.X) + Sqr(Pt.Y));
  D := ShapeMax(Limit - H - H - H, D);
  D := ShapeMax(Abs(Pt.Z) - H - H - H, D);
  FinishSolidIFS(It, Pt, D);
end;

procedure NativeborgIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  A, B, C, Density, Limit, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  RotateStock(Pt.X, Pt.Y, Pt.Z, P, 80);
  Density := OptionD(P, 72);
  A := Sin(Pt.Z * Pt.X * Density);
  B := Sin(Pt.Z * Pt.Y * Density);
  C := Sin(Pt.X * Pt.Y * Density);
  It^.Dfree1 := Abs((A - B - C) * OptionD(P, 120));
  Limit := ShapeMax(Abs(Pt.X), ShapeMax(Abs(Pt.Y), Abs(Pt.Z))) - OptionD(P, 16);
  D := ShapeMax(Limit, A + B + C) / Density;
  FinishSolidIFS(It, Pt, D);
end;

procedure NativelidinoidIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  A, B, C, Density, Limit, D: Double;
  CX, CY, CZ: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  RotateStock(Pt.X, Pt.Y, Pt.Z, P, 80);
  Density := OptionD(P, 72);
  CX := Cos(Pt.X * Density);
  CY := Cos(Pt.Y * Density);
  CZ := Cos(Pt.Z * Density);
  A := Cos(Pt.X) * Sin(Pt.X * Density) * Sin(Pt.Y);
  B := Sin(Pt.X) * Sin(Pt.Z * Density) * Cos(Pt.Z);
  C := Cos(Pt.Y) * Sin(Pt.Y * Density) * Sin(Pt.Z);
  It^.Dfree1 := Abs((A - B - C) * OptionD(P, 120));
  D := (A + B + C - (CX * CY + (CY * CZ + CZ * CX))) * PDouble(P)[0] + PDouble(P)[1];
  Limit := ShapeMax(Abs(Pt.X), ShapeMax(Abs(Pt.Y), Abs(Pt.Z))) - OptionD(P, 16);
  D := ShapeMax(Limit, D) / Density;
  FinishSolidIFS(It, Pt, D);
end;

procedure NativeschwartzIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  A, B, C, Frequency, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  RotateStock(Pt.X, Pt.Y, Pt.Z, P, 80);
  Frequency := OptionD(P, 72);
  A := Sqr(Pt.X) + Sqr(Pt.Y) + Sqr(Pt.Z) + Abs(OptionD(P, 16));
  B := 0;
  C := Cos(Pt.X * Frequency);
  if C < 0 then A := A - C else B := B + C;
  C := Cos(Pt.Y * Frequency);
  if C < 0 then A := A - C else B := B + C;
  C := Cos(Pt.Z * Frequency);
  if C < 0 then A := A - C else B := B + C;
  C := Abs(Frequency) - 1;
  D := (Sqrt(A) - Sqrt(B)) / Sqrt((C + Abs(C) + 1) * PDouble(P)[0]);
  FinishSolidIFS(It, Pt, D);
end;

procedure NativeLimpetIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  R, H, Limit, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  RotateStock(Pt.X, Pt.Y, Pt.Z, P, 88);
  R := Sqrt(Sqr(Pt.X) + Sqr(Pt.Y));
  H := (OptionD(P, 16) + R * Pt.Z) + R * OptionD(P, 84);
  Limit := OptionD(P, 72);
  D := Sqrt(Sqrt(Sqr(H) + Sqr(Pt.Z))) - Limit;
  D := ShapeMax(R - Limit - Limit - Limit, D);
  D := ShapeMax(Abs(Pt.Z) - Limit - Limit - Limit, D);
  FinishSolidIFS(It, Pt, D);
end;

procedure NativeScherkFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  Limit, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  RotateStock(Pt.X, Pt.Y, Pt.Z, P, 80);
  D := OptionD(P, 16) * Log2(Abs(Cos(Pt.X) / Cos(Pt.Y))) * OptionD(P, 72) - Pt.Z;
  Limit := ShapeMax(Abs(Pt.X), ShapeMax(Abs(Pt.Y), Abs(Pt.Z))) - PDouble(P)[0];
  D := ShapeMax(Limit, D);
  FinishSolidIFS(It, Pt, D);
end;

procedure NativegreekIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  A, H, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  RotateStock(Pt.X, Pt.Y, Pt.Z, P, 80);
  H := PDouble(P)[0];
  if (PInt64(@Pt.X)^ < 0) <> (OptionI(P, 72) = 0) then A := Pt.Y - H
  else A := Pt.Y + H;
  A := ShapeMax(Abs(A), Abs(Pt.X)) - H;
  A := A - NearestIFS(A);
  if OptionI(P, 68) = 0 then D := Sqrt(Sqr(A) + Sqr(Pt.Z))
  else D := ShapeMax(Abs(Pt.Z), Abs(A));
  D := D - OptionD(P, 16);
  FinishSolidIFS(It, Pt, D);
end;

procedure NativeroomclrIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  A, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  if Pt.Z < 0 then It^.Dfree1 := OptionD(P, 108)
  else It^.Dfree1 := OptionD(P, 116);
  D := Abs(Pt.Z) - OptionD(P, 100);
  A := Abs(Pt.Y) - OptionD(P, 92);
  if A >= D then
  begin
    D := A;
    It^.Dfree1 := OptionD(P, 124);
  end;
  A := Abs(Pt.X) - OptionD(P, 84);
  if A >= D then
  begin
    D := A;
    It^.Dfree1 := OptionD(P, 124);
  end;
  A := Sqrt(Sqr(Pt.X) + Sqr(Pt.Y) + Sqr(Pt.Z));
  D := Abs(D + A * OptionD(P, 72)) - OptionD(P, 16);
  FinishSolidIFS(It, Pt, D);
end;

procedure NativegearIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  R, Cut, Inner, Outer, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  R := Sqrt(Sqr(Pt.X) + Sqr(Pt.Y));
  Cut := SliceDistance(P, StockAngle(Pt.Y, Pt.X) * PDouble(P)[0]);
  Outer := Abs(R - OptionD(P, 72) + OptionD(P, 92)) - OptionD(P, 92);
  Inner := Abs(R - OptionD(P, 108) + OptionD(P, 116)) - OptionD(P, 116);
  D := ShapeMax(Outer, Cut);
  D := SurfaceMin(Inner, D);
  D := ShapeMax(Abs(Pt.Z) - OptionD(P, 100), D);
  FinishSolidIFS(It, Pt, D);
end;

procedure Nativegear2IFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  R, Angle, Inner, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  R := Sqrt(Sqr(Pt.X) + Sqr(Pt.Y)) - OptionD(P, 72);
  Angle := StockAngle(Pt.Y, Pt.X) * PDouble(P)[0];
  if R < 0 then Angle := Angle - OptionD(P, 108);
  D := ShapeMax(Abs(R) - OptionD(P, 92), SliceDistance(P, Angle));
  Inner := Abs(R) - OptionD(P, 116);
  D := SurfaceMin(Inner, D);
  D := ShapeMax(Abs(Pt.Z) - OptionD(P, 100), D);
  FinishSolidIFS(It, Pt, D);
end;

procedure NativepyramIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  A, U, V, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  A := Pt.Z * OptionD(P, 84);
  U := Pt.X * Sin(A) - Pt.Y * Cos(A);
  V := Pt.X * Cos(A) + Pt.Y * Sin(A);
  D := ShapeMax(U - V - Pt.Z, U + V + Pt.Z);
  D := ShapeMax(V - U - Pt.Z, D);
  D := ShapeMax(Pt.Z - U - V, D);
  D := D - OptionD(P, 16) + Sqrt(Sqr(U) + Sqr(V) + Sqr(Pt.Z)) * OptionD(P, 72);
  FinishSolidIFS(It, Pt, D);
end;

procedure NativeUmbrellaIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  A, B, Limit, Thickness, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  A := Pt.X;
  B := Pt.Z;
  if OptionI(P, 80) <> 0 then
  begin
    A := Pt.Z;
    B := Pt.X;
  end;
  Thickness := OptionD(P, 72);
  D := (Abs(Sqr(A) - B * Pt.Y * Pt.Y + Thickness) - Thickness) * PDouble(P)[0];
  if D > 1 then D := Sqrt(Sqrt(D));
  Limit := OptionD(P, 16);
  D := ShapeMax(ShapeMax(Abs(B) - Limit, ShapeMax(Abs(Pt.Y) - Limit, Abs(A) - Limit)), D);
  It^.Dfree1 := Abs((Pt.Y * A - B) * OptionD(P, 88) +
                    It^.ItResultI * OptionD(P, 96) + OptionD(P, 104));
  FinishSolidIFS(It, Pt, D);
end;

procedure NativePSphereIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  R, H, Limit, A, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  H := Pt.Z;
  case OptionI(P, 96) of
     1: begin H := Pt.X; Pt.X := Pt.Z; end;
    -1: begin H := Pt.Y; Pt.Y := Pt.Z; end;
  end;
  if OptionI(P, 100) <> 0 then H := -H;
  R := Sqr(Pt.X) + Sqr(Pt.Y);
  Limit := OptionD(P, 16);
  A := Sqr(Limit) - R;
  R := Sqrt(R);
  A := Sqrt(A + Abs(A));
  D := Abs(Ln((A + Limit) / R) * Limit - A - H) - OptionD(P, 84);
  D := D * Abs(R * PDouble(P)[0] + PDouble(P)[1]);
  D := ShapeMax(R - OptionD(P, 72), D);
  D := ShapeMax(OptionD(P, 92) - R, D);
  FinishSolidIFS(It, Pt, D);
end;

procedure NativetritgridIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  A, B, D: Double;
  K: PDouble;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  RotateStock(Pt.X, Pt.Y, Pt.Z, P, 80);
  K := P;
  D := OptionD(P, 72) - Pt.X;
  D := Abs(D - ShapeSector(D));
  A := Pt.X * K[0] + Pt.Y * K[1];
  B := Pt.Y * K[1] - Pt.X * K[0];
  A := Abs(A - ShapeSector(A));
  B := Abs(B - ShapeSector(B));
  A := SurfaceMin(B, A);
  D := SurfaceMin(A, D);
  D := Sqrt(Sqr(D) + Sqr(Pt.Z)) - OptionD(P, 16);
  FinishSolidIFS(It, Pt, D);
end;

procedure NativesliceExIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  A, B, Radius, T, D: Double;
  Mode: Integer;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  Mode := OptionI(P, 120);
  Radius := Sqr(Pt.X) + Sqr(Pt.Y);
  A := SliceDistance(P, ShapeAngle(Pt, Pt.Z * OptionD(P, 100)) * PDouble(P)[0]);
  B := StockAngle(Sqrt(Radius), Pt.Z) * PDouble(P)[0];
  B := SectorDistance(P, B, OptionD(P, 116), OptionD(P, 108));
  if Mode = 2 then
  begin
    A := -A;
    B := -B;
  end;
  if (Mode = 1) or (Mode = 2) then
  begin
    A := SurfaceMin(B, A);
  end
  else A := ShapeMax(B, A);
  T := OptionD(P, 92);
  D := Abs(Sqrt(Radius + Sqr(Pt.Z)) - OptionD(P, 72) + T) - T;
  D := ShapeMax(D, A);
  FinishSolidIFS(It, Pt, D);
end;

procedure NativeKleinBotTIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  A, B, R, S, T, D: Double;
  K: PDouble;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  K := P;
  R := OptionD(P, 16);
  S := OptionD(P, 72);
  T := OptionD(P, 84);
  if Pt.Y < 0 then A := Pt.X + K[0] else A := Pt.X - K[0];
  A := Sqrt(Sqr(A) + Sqr(Pt.Y)) - K[0];
  A := Abs(Sqrt(Sqr(A) + Sqr(Pt.Z)) - R) - T;
  if Pt.Y < 0 then
  begin
    B := Sqrt(Sqr(Pt.X) + Sqr(Pt.Y)) - K[1];
    B := Sqrt(Sqr(B) + Sqr(Pt.Z)) -
      (StockAngle(Pt.Y, Pt.X) * K[4] * (S + S) + R);
    A := A + (Abs(B) - B);
    B := Abs(B) - T;
  end
  else
  begin
    B := Sqrt(Sqr(Pt.X + K[1]) + Sqr(Pt.Z)) + S - R;
    B := Abs(Sqrt(Sqr(B) + Sqr(Pt.Y)) - S) - T;
  end;
  D := SurfaceMin(B, A);
  FinishSolidIFS(It, Pt, D);
end;

procedure NativeloxodromeIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  A, Width, Period, T, Cut, D: Double;
  Side: Integer;
  K: PDouble;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  K := P;
  Side := 0;
  Cut := K[3];
  if Abs(Pt.Z) <= K[4] then
  begin
    A := OptionD(P, 72) * Math.Log2(1 - Abs(Pt.Z));
    if PInt64(@Pt.Z)^ < 0 then A := -A;
    Period := OptionD(P, 84);
    Width := OptionD(P, 16);
    A := ShapeAngle(Pt, A + OptionD(P, 92)) * K[0] / Period;
    Side := ShapeSector(A);
    A := Abs((A - Side) * Period);
    Cut := -((A / Width - 1) * Width * K[1]);
  end;
  T := OptionD(P, 100);
  D := Sqrt(Sqr(Pt.X) + Sqr(Pt.Y) + Sqr(Pt.Z)) - K[5];
  D := ShapeMax(Abs(D + T) - T, Cut);
  It^.Dfree1 := Abs(It^.ItResultI * OptionD(P, 108) + OptionD(P, 116) +
    Side * OptionD(P, 124));
  FinishSolidIFS(It, Pt, D);
end;

procedure Nativeloxodrome2IFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  A, Cut, D: Double;
  Style: Integer;
  K: PDouble;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  K := P;
  Cut := K[3];
  A := Abs(Pt.Z);
  if A <= K[4] then
  begin
    Style := OptionI(P, 120);
    if Style < 0 then A := Sin(A * K[6]);
    if (Style <> 1) and (Style <> -1) then A := 1 - A;
    A := OptionD(P, 72) * Math.Log2(A);
    if PInt64(@Pt.Z)^ < 0 then A := -A;
    Cut := SliceDistance(P, ShapeAngle(Pt, A + OptionD(P, 92)) * K[0]);
  end;
  D := Sqr(Pt.X) + Sqr(Pt.Y) + Sqr(Pt.Z) * OptionD(P, 108);
  D := (Sqrt(Abs(D - OptionD(P, 116))) - OptionD(P, 100)) * K[2];
  D := ShapeMax(D, Cut);
  D := ShapeMax(Abs(Pt.Z) - K[5], D);
  FinishSolidIFS(It, Pt, D);
end;

procedure NativetrifoliumIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  A, B, D: Double;
  K: PDouble;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  RotateStock(Pt.X, Pt.Y, Pt.Z, P, 80);
  K := P;
  A := Sqr(Sqr(Pt.X) + Sqr(Pt.Y)) + Abs(Sqr(Pt.Z) * Pt.Z * OptionD(P, 16));
  B := Pt.X * (Sqr(Pt.X) + Sqr(Pt.Y) * K[0]) * OptionD(P, 72);
  if B < 0 then B := -B
  else
  begin
    A := A + B;
    B := 0;
  end;
  D := (Sqrt(Sqrt(A)) - Sqrt(Sqrt(B))) * K[1];
  D := ShapeMax(Abs(Pt.Z) - K[2], D);
  A := Sqrt(Sqr(Pt.X) + Sqr(Pt.Y) + Sqr(Pt.Z));
  It^.Dfree1 := Abs(A * OptionD(P, 120) + It^.ItResultI * OptionD(P, 128) +
    OptionD(P, 136));
  FinishSolidIFS(It, Pt, D);
end;

procedure NativeYinYangIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  A, R, S, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  RotateStock(Pt.X, Pt.Y, Pt.Z, P, 88);
  R := OptionD(P, 16);
  S := OptionD(P, 72);
  A := Sqrt(Sqr(Pt.X) + Sqr(Pt.Y)) - R - R;
  D := Sqrt(Sqr(A) + Sqr(Pt.Z)) - S;
  A := Abs(Pt.X) + R * PDouble(P)[0];
  A := Sqrt(Sqr(A) + Sqr(Pt.Y) + Sqr(Pt.Z)) - OptionD(P, 84);
  D := SurfaceMin(A, D);
  if Pt.Y < 0 then A := Pt.X + R else A := Pt.X - R;
  A := Sqrt(Sqr(A) + Sqr(Pt.Y)) - R;
  A := Sqrt(Sqr(A) + Sqr(Pt.Z)) - S;
  D := SurfaceMin(A, D);
  FinishSolidIFS(It, Pt, D);
end;

procedure NativediniIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  I: Integer;
  R, H, Limit, A, B, Turn, Pitch, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  D := PDouble(P)[2];
  H := Pt.Z;
  case OptionI(P, 96) of
     1: begin H := Pt.X; Pt.X := Pt.Z; end;
    -1: begin H := Pt.Y; Pt.Y := Pt.Z; end;
  end;
  if OptionI(P, 100) <> 0 then H := -H;
  R := Sqr(Pt.X) + Sqr(Pt.Y);
  Limit := OptionD(P, 16);
  A := Sqr(Limit) - R;
  R := Sqrt(R);
  A := Sqrt(A + Abs(A));
  A := Ln((A + Limit) / R) * Limit - A;
  Pitch := OptionD(P, 108);
  for I := 1 to 3 do
  begin
    Turn := StockAngle(Pt.Y - Pt.X, Pt.Y + Pt.X) * Pitch;
    B := Abs(A - Turn - H) - OptionD(P, 84);
    B := B * Abs(R * PDouble(P)[0] + PDouble(P)[1]);
    B := ShapeMax(R - OptionD(P, 72), B);
    B := ShapeMax(OptionD(P, 92) - R, B);
    B := ShapeMax(-Pt.Y, B);
    D := SurfaceMin(B, D);
    Pt.X := -Pt.X;
    Pt.Y := -Pt.Y;
    H := H + Pitch * Pi;
  end;
  FinishSolidIFS(It, Pt, D);
end;

procedure Nativetritgrid2IFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  U, V, Wt, A, B, D: Double;
  K: PDouble;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  RotateStock(Pt.X, Pt.Y, Pt.Z, P, 80);
  K := P;
  U := OptionD(P, 72) - Pt.X;
  V := Pt.X * K[0] + Pt.Y * K[1];
  Wt := Pt.Y * K[1] - Pt.X * K[0];
  if SkipThirdEdge(Wt) then D := K[2] else D := Abs(U - ShapeSector(U));
  if SkipThirdEdge(U) then A := K[2] else A := Abs(V - ShapeSector(V));
  if SkipThirdEdge(V) then B := K[2] else B := Abs(Wt - ShapeSector(Wt));
  A := SurfaceMin(B, A);
  D := SurfaceMin(A, D);
  D := Sqrt(Sqr(D) + Sqr(Pt.Z)) - OptionD(P, 16);
  FinishSolidIFS(It, Pt, D);
end;

procedure NativehextgridIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  A, B, XStep, YStep, Style, D: Double;
  K: PDouble;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  RotateStock(Pt.X, Pt.Y, Pt.Z, P, 80);
  K := P;
  A := Abs(Sqr(Pt.Z) * K[0] + OptionD(P, 16));
  B := 0;
  Style := OptionD(P, 72);
  XStep := Pt.X * K[4];
  YStep := Pt.Y * K[3];
  AccumulateSigned(Cos(Pt.Y * K[2]), A, B);
  AccumulateSigned(Cos(XStep - YStep), A, B);
  AccumulateSigned(Cos(XStep + YStep), A, B);
  YStep := Pt.Y * K[1];
  AccumulateSigned(Cos(Pt.X * K[5]) * Style, A, B);
  AccumulateSigned(Cos(YStep - XStep) * Style, A, B);
  AccumulateSigned(Cos(XStep + YStep) * Style, A, B);
  D := Sqrt(A) - Sqrt(B);
  FinishSolidIFS(It, Pt, D);
end;

procedure Nativehextgrid3IFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  RotateStock(Pt.X, Pt.Y, Pt.Z, P, 80);
  D := HexLine(P, Pt.X, Pt.Y);
  D := Sqrt(Sqr(D) + Sqr(Pt.Z)) - OptionD(P, 16);
  FinishSolidIFS(It, Pt, D);
end;

procedure NativehexgridIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  RotateStock(Pt.X, Pt.Y, Pt.Z, P, 80);
  D := Abs(HexLine(P, Pt.X, Pt.Y));
  D := ShapeMax(Abs(Pt.Z) - OptionD(P, 136), D) - OptionD(P, 16);
  FinishSolidIFS(It, Pt, D);
end;

procedure Nativehextgrid4IFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  A, B, U, V, Period, Shift, Width, D: Double;
  K: PDouble;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  RotateStock(Pt.X, Pt.Y, Pt.Z, P, 80);
  K := P;
  Period := K[1] * OptionD(P, 72);
  Shift := Period * OptionD(P, 120);
  Width := Period * OptionD(P, 128);
  Pt.X := Abs(Pt.X);
  D := HexSegment(Pt.X, -Pt.Y, Period, Shift, Width);
  U := Pt.X * K[0];
  V := Pt.Y * K[2];
  A := HexSegment(U - V, Pt.Y * K[0] + Pt.X * K[2], Period, Shift, Width);
  B := HexSegment(U + V, Pt.Y * K[0] - Pt.X * K[2], Period, Shift, Width);
  A := SurfaceMin(B, A);
  D := SurfaceMin(A, D);
  D := Sqrt(Sqr(D) + Sqr(Pt.Z)) - OptionD(P, 16);
  FinishSolidIFS(It, Pt, D);
end;

procedure NativecayleySurfIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  A, B, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  RotateStock(Pt.X, Pt.Y, Pt.Z, P, 80);
  A := 0;
  B := 0;
  AccumulateSigned(Sqr(Pt.X) * Pt.Y, A, B);
  AccumulateSigned(Sqr(Pt.X) * Pt.Z, A, B);
  AccumulateSigned(Sqr(Pt.Y) * Pt.X, A, B);
  AccumulateSigned(Sqr(Pt.Y) * Pt.Z, A, B);
  AccumulateSigned(Sqr(Pt.Z) * Pt.Y, A, B);
  AccumulateSigned(Sqr(Pt.Z) * Pt.X, A, B);
  A := Abs(A * OptionD(P, 72));
  B := Abs(B * OptionD(P, 72));
  AccumulateSigned(Pt.X * Pt.Y * 2, B, A);
  AccumulateSigned(Pt.X * Pt.Z * 2, B, A);
  AccumulateSigned(Pt.Y * Pt.Z * 2, B, A);
  D := (Sqrt(Sqrt(A)) - Sqrt(Sqrt(B))) * PDouble(P)[0];
  D := ShapeMax(Sqrt(Sqr(Pt.X) + (Sqr(Pt.Y) + Sqr(Pt.Z))) - OptionD(P, 16), D);
  FinishSolidIFS(It, Pt, D);
end;

procedure NativeWeirdCubeIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  K: PDouble;
  A, B, XX, YY, ZZ, XY, YZ, XZ, H, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  RotateStock(Pt.X, Pt.Y, Pt.Z, P, 80);
  K := P;
  H := OptionD(P, 72);
  XX := Sqr(Pt.X);
  YY := Sqr(Pt.Y);
  ZZ := Sqr(Pt.Z);
  XY := Pt.X * Pt.Y;
  YZ := Pt.Y * Pt.Z;
  XZ := Pt.X * Pt.Z;
  A := (Sqr(XY) + (Sqr(YZ) + Sqr(XZ))) * K[1];
  B := 0;
  AccumulateSigned(Pt.X * XX * (Pt.Y + Pt.Z) * K[0], A, B);
  AccumulateSigned(Pt.Y * YY * (Pt.X + Pt.Z) * K[0], A, B);
  AccumulateSigned(Pt.Z * ZZ * (Pt.X + Pt.Y) * K[0], A, B);
  AccumulateSigned(Pt.X * YZ * H, A, B);
  AccumulateSigned((XX * K[3] * H + 1) * YZ * K[4], A, B);
  AccumulateSigned((YY * K[3] * H + 1) * XZ * K[4], A, B);
  AccumulateSigned((ZZ * K[3] * H + 1) * XY * K[4], A, B);
  D := (Sqrt(Sqrt(A)) - Sqrt(Sqrt(B))) * K[5];
  D := ShapeMax(Sqrt(XX + (YY + ZZ)) - OptionD(P, 16), D);
  FinishSolidIFS(It, Pt, D);
end;

procedure NativeNewMengerIFS(var x, y, z, w: Double; It: TPIteration3D);
begin
  MeasureNewMenger(x, y, z, It, False);
end;

procedure NativeNewMenger2IFS(var x, y, z, w: Double; It: TPIteration3D);
begin
  MeasureNewMenger(x, y, z, It, True);
end;

procedure NativeKnots2IFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  K: PDouble;
  I, Count: Integer;
  R, Angle, A, B, C, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  K := P;
  R := Sqrt(Sqr(Pt.Y) + Sqr(Pt.X));
  Angle := StockAngle(Pt.Y, Pt.X);
  Count := Max(1, OptionI(P, 100));
  D := K[2];
  for I := 1 to Count do
  begin
    Angle := Angle + K[1];
    C := Angle / OptionI(P, 80);
    A := Cos(C * OptionI(P, 84)) * OptionD(P, 96) + R - OptionD(P, 16);
    B := Sin(C * OptionI(P, 88)) * OptionD(P, 96) + Pt.Z - OptionD(P, 16);
    C := Sqrt(Sqr(B) + Sqr(A));
    D := SurfaceMin(C, D);
  end;
  D := D - OptionD(P, 72);
  FinishSolidIFS(It, Pt, D);
end;

procedure NativegnarlyIFS(var x, y, z, w: Double; It: TPIteration3D);
begin
  MeasureGnarly(x, y, z, It, False);
end;

procedure Nativegnarly3IFS(var x, y, z, w: Double; It: TPIteration3D);
begin
  MeasureGnarly(x, y, z, It, True);
end;

procedure NativeducksIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  K: PDouble;
  Flip: Boolean;
  I, Count: Integer;
  Limit, Height, SeedX, SeedY, A, B, U, V, Acc, Color, Trap, D: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  K := P;
  Flip := Odd(OptionI(P, 84));
  Height := OptionD(P, 72);
  Limit := (Abs(Height) + K[2]) * K[1] + ExtIteration(It)^.Rold;
  if not Flip and not (Limit >= Abs(Pt.Z)) then
  begin
    FinishSolidIFS(It, Pt, -Pt.Z);
    Exit;
  end;
  if Flip then ExchangeStockAxes(Pt.X, Pt.Z);
  SeedX := OptionD(P, 92);
  SeedY := OptionD(P, 100);
  U := Pt.X;
  V := Pt.Y;
  Acc := 0;
  Count := OptionI(P, 80);
  for I := 1 to Max(1, Count) do
  begin
    A := Ln(Sqr(V) + Sqr(U)) * K[0] + SeedX;
    B := StockAngle(Abs(V), U) + SeedY;
    U := A * OptionS(P, 108) - B * OptionS(P, 104);
    V := A * OptionS(P, 104) + B * OptionS(P, 108);
    Acc := Acc * OptionD(P, 16) + Sqrt(Sqr(V) + Sqr(U));
  end;
  D := Ln(Acc + 1);
  Color := OptionD(P, 116);
  Trap := D;
  if Color <= 0 then Trap := Sqr(Trap);
  It^.Dfree1 := Abs(Trap * Color);
  D := D / Count * Height - Pt.Z;
  FinishSolidIFS(It, Pt, D);
end;
