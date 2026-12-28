procedure NativeDiscoballIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  K: PDouble;
  Pt: TStockShape;
  D: Double;

  function Facet(A, B: Double; N: Integer): Double;
  var
    Sector, SN, CS: Double;
  begin
    Sector := NearestIFS((K[2] - StockAngle(A, B)) * K[0] * N);
    Math.SinCos(Sector / N * K[1], SN, CS);
    Result := A * CS + B * SN;
  end;

begin
  P := It^.PVar;
  K := P;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 68);
  D := Facet(Pt.X, Pt.Y, OptionI(P, 12));
  D := Facet(D, Pt.Z, OptionI(P, 16));
  FinishSolidIFS(It, Pt, Abs(D - OptionD(P, 76)) - OptionD(P, 84));
end;

procedure DodecaFold(var A, B, C: Double; K: PDouble);
var
  I: Integer;
  D: Double;
begin
  for I := 1 to 2 do
  begin
    A := Abs(A);
    B := Abs(B);
    C := Abs(C);
    D := A * K[0] + (B * K[1] + C * K[2]);
    D := -(D + Abs(D));
    A := D * K[0] + A;
    B := D * K[1] + B;
    C := D * K[2] + C;
    D := A * K[1] + (-B * K[2] - C * K[0]);
    D := D + Abs(D);
    A := -D * K[1] + A;
    B := D * K[2] + B;
    C := D * K[0] + C;
  end;
end;

procedure FoldCutIFS(var x, y, z: Double; It: TPIteration3D; Twelve: Boolean);
var
  P: Pointer;
  K: PDouble;
  Pt: TStockShape;
  A, B, C, R, S, D: Double;
begin
  P := It^.PVar;
  K := P;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 68);
  A := Pt.X;
  B := Pt.Y;
  C := Pt.Z;
  if Twelve then DodecaFold(A, B, C, K);
  A := Abs(A);
  B := Abs(B);
  C := Abs(C);
  S := Sqrt(Sqr(A) + Sqr(B) + Sqr(C));
  if not Twelve then
  begin
    if not (C > B) then ExchangeStockAxes(C, B);
    if not (C > A) then ExchangeStockAxes(C, A);
    ExchangeStockAxes(C, B);
    if not (C > A) then ExchangeStockAxes(C, A);
  end;
  D := C * OptionD(P, 100) + B * OptionD(P, 84);
  D := D + A * OptionD(P, 92) - OptionD(P, 16);
  R := OptionD(P, 76);
  S := S - Abs(R);
  // A negative radius, including -0, selects intersection.
  if PInt64(@R)^ < 0 then D := ShapeMax(S, D)
  else if not (S > D) then D := S;
  FinishSolidIFS(It, Pt, D);
end;

procedure NativeFoldcut8IFS(var x, y, z, w: Double; It: TPIteration3D);
begin
  FoldCutIFS(x, y, z, It, False);
end;

procedure NativeFoldcut12IFS(var x, y, z, w: Double; It: TPIteration3D);
begin
  FoldCutIFS(x, y, z, It, True);
end;

procedure NativeHeartKluchIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  K: PDouble;
  Pt: TStockShape;
  XX, ZZ, R, A, D: Double;
begin
  P := It^.PVar;
  K := P;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 68);
  RotateStock(Pt.X, Pt.Y, Pt.Z, P, 80);
  XX := Sqr(Pt.X);
  ZZ := Sqr(Pt.Z);
  R := Sqrt(XX + (ZZ + Sqr(Pt.Y))) - K[6];
  A := ZZ * K[2] / (Sqr(Sqr(Abs(Pt.Y - K[0]))) + K[1]);
  D := Sqrt(Sqrt(A + XX)) * K[4] + Pt.Y * K[3];
  D := Sqrt(Sqr(D) + XX + ZZ * K[5]) - 1;
  FinishSolidIFS(It, Pt, ShapeMax(R, D));
  It^.Dfree1 := Abs(OptionD(P, 16) + It^.ItResultI * OptionD(P, 76));
end;

procedure PolyTubeIFS(var x, y, z: Double; It: TPIteration3D; Dodeca: Boolean);
var
  P: Pointer;
  Pt: TStockShape;
  A, B, C, D, Sphere: Double;

  procedure RotateTube(var U, V: Double; At: PtrUInt);
  var
    SN, CS, NewV: Double;
  begin
    SN := OptionD(P, At);
    CS := OptionD(P, At + 8);
    NewV := U * SN + V * CS;
    U := U * CS - V * SN;
    V := NewV;
  end;

begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 48, 72, 108);
  // This pair of shapes folds the YZX permutation of the scaled orbit.
  A := Pt.Y;
  B := Pt.Z;
  C := Pt.X;
  if Dodeca then
  begin
    DodecaFold(A, B, C, P);
    A := Abs(A);
    B := Abs(B);
    C := Abs(C);
  end
  else
  begin
    C := -C;
    if C >= B then ExchangeStockAxes(C, B);
    if C >= A then ExchangeStockAxes(C, A);
    C := -C;
    ExchangeStockAxes(C, B);
    C := -C;
    if C >= A then ExchangeStockAxes(C, A);
    C := -C;
    ExchangeStockAxes(C, B);
    if C < B then ExchangeStockAxes(C, B);
    if C < A then ExchangeStockAxes(C, A);
    ExchangeStockAxes(C, B);
    if C < A then ExchangeStockAxes(C, A);
  end;
  RotateTube(A, C, 80);
  RotateTube(A, B, 96);
  B := B - OptionD(P, 24);
  C := C - OptionD(P, 32);
  D := Sqrt(Sqr(B) + Sqr(C)) - OptionD(P, 16);
  Sphere := Sqrt(Sqr(Abs(A) - OptionD(P, 116)) + Sqr(B) + Sqr(C)) - OptionD(P, 124);
  if Sphere > D then It^.Dfree1 := OptionD(P, 132)
  else
  begin
    D := Sphere;
    It^.Dfree1 := OptionD(P, 140);
  end;
  FinishSolidIFS(It, Pt, D);
end;

procedure NativeTetratubeIFS(var x, y, z, w: Double; It: TPIteration3D);
begin
  PolyTubeIFS(x, y, z, It, False);
end;

procedure NativeDodecatubeIFS(var x, y, z, w: Double; It: TPIteration3D);
begin
  PolyTubeIFS(x, y, z, It, True);
end;

// The stock Seashell loads the apply flag and color step at the same
// byte positions as HeartKluch even with the duplicated X offset.
procedure NativeSeashell(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  A, B, D, Skew, SN, CS, Limit: Double;

  function ShellPower(V, Exponent: Double): Double;
  begin
    // At zero the original FPREM of the logarithm is unordered.
    if V = 0 then Result := NaN else Result := Power(Abs(V), Exponent);
  end;

begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 68);
  RotateStock(Pt.X, Pt.Y, Pt.Z, P, 88);
  Limit := Abs(Pt.Z - PDouble(P)[0]) - PDouble(P)[0];
  Pt.Z := -ShellPower(Pt.Z - 1, OptionD(P, 160));
  Skew := OptionD(P, 128);
  Math.SinCos(ShellPower(Pt.Z, OptionD(P, 152)) * Skew, SN, CS);
  A := Pt.X * SN - Pt.Y * CS;
  B := Pt.X * CS + Pt.Y * SN + Pt.Z * OptionD(P, 136);
  D := Sqrt(Sqr(A) + Sqr(B));
  if Abs(Skew) > 1 then D := D / Sqrt(Abs(Skew));
  D := D + Pt.Z * OptionD(P, 144);
  FinishSolidIFS(It, Pt, ShapeMax(Limit, D));
  It^.Dfree1 := Abs(OptionD(P, 16) + It^.ItResultI * OptionD(P, 76));
end;

procedure NativeHelistairsIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  K: PDouble;
  Pt: TStockShape;
  N, Index: Integer;
  D, Radius, Position, Width, Height, Half, Period, T, Angle, H: Double;
begin
  P := It^.PVar;
  K := P;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 68);
  RotateStock(Pt.X, Pt.Y, Pt.Z, P, 80);
  Position := OptionD(P, 140);
  if Position > 0 then Radius := Sqrt(Sqr(Pt.X) + Sqr(Pt.Y))
  else Radius := ShapeMax(Abs(Pt.Y), Abs(Pt.X));
  Radius := Radius - Abs(Position);
  Width := OptionD(P, 148);
  N := OptionI(P, 116);
  T := StockAngle(Pt.Y, Pt.X) * K[1] * N;
  Index := ShapeSector(T);
  Angle := (T - Index) * K[2] / N;
  Height := OptionD(P, 124);
  Half := -Abs(Height) * K[3];
  Period := Abs(Height * N);
  H := Pt.Z - Index * Abs(Height);
  H := H - NearestIFS(H / Period) * Period;
  if PInt64(@Height)^ < 0 then
  begin
    if -H > Angle - Half then D := H - Half
    else if not (-H > Angle + Half) then D := H + Half
    else D := -Angle;
    D := ShapeMax(Abs(Radius) - Width, Abs(D) - OptionD(P, 132));
  end
  else
  begin
    if PInt64(@H)^ >= 0 then Angle := -Angle;
    D := ShapeMax(Angle, Abs(Abs(H) + Half)) - OptionD(P, 132);
    D := ShapeMax(Radius - Width, D);
    if not (Radius + Width > D) then D := Radius + Width;
  end;
  FinishSolidIFS(It, Pt, D);
  It^.Dfree1 := Abs(OptionD(P, 16) + It^.ItResultI * OptionD(P, 76));
end;

procedure NativeNewFoldCutIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  A, B, C, U, V, W0, Largest, IterScale, Scale, Bound, Plane, D: Double;
  Mode, Count, I: Integer;

  procedure Sort;
  begin
    if not (A > B) then ExchangeStockAxes(A, B);
    if not (A > C) then ExchangeStockAxes(A, C);
    if not (B > C) then ExchangeStockAxes(B, C);
  end;

begin
  P := It^.PVar;
  Scale := OptionD(P, 32);
  A := x * Scale;
  B := y * Scale;
  C := z * Scale;
  Mode := OptionI(P, 76);
  // Offsets enter the permanent orbit separately from the folded point.
  if Mode >= 0 then
  begin
    x := A + OptionD(P, 64);
    y := B + OptionD(P, 56);
    z := C + OptionD(P, 48);
    It^.VaryScale := It^.VaryScale * Scale;
  end;
  D := PDouble(P)[0];
  Count := OptionI(P, 104) and 31;
  IterScale := OptionD(P, 16);
  Bound := 1;
  for I := 1 to Max(1, Count) do
  begin
    RotateStock(A, B, C, P, 108);
    U := A * IterScale;
    V := B * IterScale;
    W0 := C * IterScale;
    Largest := ShapeMax(ShapeMax(Abs(U), Abs(V)), Abs(W0));
    A := Abs(U) - OptionD(P, 64);
    B := Abs(V) - OptionD(P, 56);
    C := Abs(W0) - OptionD(P, 48);
    Sort;
    A := A - OptionD(P, 84);
    B := B - OptionD(P, 92);
    C := C - OptionD(P, 100);
    Sort;
    Bound := Abs(Bound * IterScale);
    Plane := A * OptionS(P, 72) + B * OptionS(P, 68);
    if IterScale < 0 then Plane := -Plane;
    D := Min(D, ShapeMax(Plane, Largest - 1) / Bound);
    if Mode <= 0 then
    begin
      A := U;
      B := V;
      C := W0;
    end;
  end;
  if Mode >= 0 then D := D / Scale;
  It^.Rout := D;
end;

procedure NativeRoomDoorsIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  K: PDouble;
  N, Sector, Period: Integer;
  A, B, C, SN, CS, Scale, Height, Wall, Roof, WallX, Width, Arc, Center,
  Side, Cap, Curve, Color, D: Double;
begin
  P := It^.PVar;
  K := P;
  Scale := OptionD(P, 48);
  N := OptionI(P, 76);
  A := x * Scale;
  B := y * Scale;
  Sector := ShapeSector((K[3] - StockAngle(A, B)) * K[1] * N);
  Math.SinCos(Sector / N * K[2], SN, CS);
  C := A * CS - B * SN + OptionD(P, 72);
  A := A * SN + B * CS + OptionD(P, 64);
  B := z * Scale + OptionD(P, 56);
  if N >= 0 then
  begin
    x := C;
    y := A;
    z := B;
    It^.VaryScale := It^.VaryScale * Scale;
  end;
  WallX := B * OptionD(P, 92) + C * OptionD(P, 100);
  Wall := OptionD(P, 16);
  D := Abs(Wall) - Abs(WallX);
  Period := OptionI(P, 120);
  if (Period <= 0) or ((((Int64(Sector) + 256) and $FFFFFFFF) mod Period) = 1) then
  begin
    Width := OptionD(P, 84);
    Side := Abs(A) * OptionD(P, 116) - B * OptionD(P, 108) - Width;
    Cap := -OptionD(P, 32) - B;
    Arc := OptionD(P, 128);
    Center := 0;
    if Arc <= 0 then
    begin
      Center := Arc;
      Arc := Width - Arc;
    end;
    Curve := Sqrt(Sqr(Cap) + Sqr(Abs(A) - Center)) - Arc;
    D := Min(D, ShapeMax(Min(Curve, Cap), Side));
  end;
  D := -D;
  Height := OptionD(P, 24);
  Color := It^.ItResultI * OptionD(P, 136) + OptionD(P, 144);
  if PInt64(@Wall)^ < 0 then
  begin
    Roof := ShapeMax(WallX + Wall, Abs(B + Height) + Wall);
    if (Roof + K[4] * ExtIteration(It)^.Rold <= 0) and (OptionD(P, 152) > 0) then
      Color := OptionD(P, 152);
    D := Min(Roof, D);
  end;
  Height := Height * K[0];
  D := ShapeMax(Abs(B + Height) - Height, D);
  It^.Dfree1 := Color;
  if N < 0 then D := D / Scale;
  It^.Rout := D;
end;

// The stock cell pattern depends on the high and low halves of an unsigned
// 32-bit product. Preserve wraparound without relying on pointer size.
function CubeCell(Value, Bias, Seed: Cardinal): Cardinal; inline;
var
  T: QWord;
begin
  T := QWord(Cardinal(Value - Bias)) * Value + Seed;
  Result := ((T shr 8) xor (T shl 8)) and $FFFF;
end;

procedure NativeRandCubesIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  K: PDouble;
  Pt: TStockShape;
  IX, IY, Mode: Integer;
  A, B, C, Seed, Flight: Cardinal;
  Product: QWord;
  U, V, H, DX, DY, DZ, R, S, D, Pillar: Double;
  Offset, Roundness: Single;

  function Cap(Value: Double): Double; inline;
  begin
    Value := Value - DZ;
    Result := Sqr((Value - Abs(Value)) * K[1]);
  end;

  function Corner(Value: Double): Double; inline;
  begin
    Result := Sqr((Value + Abs(Value)) * K[1]);
  end;

begin
  P := It^.PVar;
  K := P;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  IX := ShapeSector(Pt.X);
  IY := ShapeSector(Pt.Y);
  U := Abs(Pt.X - IX);
  V := Abs(Pt.Y - IY);
  A := Cardinal(IX) xor $9D81;
  B := Cardinal(IY) xor $B641;
  Product := QWord(A) * B;
  Seed := not Cardinal(Product);
  A := (B or $5A5A) xor (A and $5A5A);
  B := (Cardinal(Product shr 32) or $5A5A) xor (Seed and $5A5A);
  A := CubeCell(A, Cardinal(OptionI(P, 88)), Seed);
  B := CubeCell(B, Cardinal(OptionI(P, 92)), Seed);
  C := ((A shr 6) xor (B shl 6)) and $FFFF;
  Flight := (A and $AAAA) xor (B and $5555);
  H := Pt.Z - Flight * K[0] * OptionD(P, 108);
  DX := OptionD(P, 16);
  DY := OptionD(P, 72);
  DZ := C * K[0] * OptionD(P, 84);
  It^.Dfree1 := C * K[2];
  if (A and $40) = 0 then Mode := OptionI(P, 96) else Mode := OptionI(P, 100);
  R := A * K[0] * DX + (1 - DX) * K[1];
  S := B * K[0] * DY + (1 - DY) * K[1];
  Pillar := Abs(H) + DZ;
  case Mode of
    1: D := Sqrt(Sqr(U) + Sqr(V)) + R - B * K[0] * DY * Abs(H);
    2: D := Sqrt(Sqr(U) + Sqr(V) - Sqr(H) * (A * K[3] * DX)) + S;
    3: D := ShapeMax(V - B * K[0] * DY * Abs(H), U - A * K[0] * DX * Abs(H)) + K[1];
    4: begin
         if A >= B then ExchangeStockAxes(U, V);
         D := ShapeMax(Sqrt(Cap(H) + Sqr(V)) + S, U + R);
         Pillar := H;
       end;
    5: begin
         if A >= B then
         begin
           ExchangeStockAxes(U, V);
           C := A;
           A := B;
           B := C;
         end;
         Offset := Abs(A * K[5] * DX);
         Roundness := B * K[4] * DY;
         R := Cap(H);
         // The file stores two Singles and reloads them before squaring.
         S := Roundness;
         D := Sqrt(R + Sqr(V) + Sqr(U) + Offset * Sqr(S));
         D := D + Sqrt(Sqrt(R + Sqr(U))) * Roundness;
         Pillar := H;
       end;
    6: begin
         Roundness := B * K[4] * DY;
         R := R - Roundness;
         Offset := R;
         D := Sqrt(Corner(R + U) + Corner(V + Offset) + Corner(Pillar + Offset));
         FinishSolidIFS(It, Pt, D + Roundness);
         Exit;
       end;
  else
    D := ShapeMax(V + S, U + R);
  end;
  FinishSolidIFS(It, Pt, ShapeMax(D, Pillar));
end;
