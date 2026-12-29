procedure FinishFoldIFS(It: TPIteration3D; const Pt: TStockShape; D: Extended); inline;
begin
  if not Pt.Apply then D := D / Pt.Scale;
  It^.Rout := D;
end;

procedure NativeGnarly2IFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  K: PDouble;
  Pt: TStockShape;
  Flip: Boolean;
  I, Count: Integer;
  Beta, Alpha, Step, Gamma, Amplitude, Color: Double;
  U, V, NextV, Wave, D, Trap, Limit: Extended;
begin
  P := It^.PVar;
  K := PDouble(P);
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  Amplitude := OptionD(P, 72);
  Flip := Odd(OptionI(P, 84));
  Limit := (Abs(Extended(Amplitude)) + K[1]) * K[0] + ExtIteration(It)^.Rold;
  // With Flip set the stock shortcut reads past the local coordinates into
  // saved registers. Use the full calculation in that case.
  if not Flip and not (Limit >= Abs(Pt.Z)) then
  begin
    FinishFoldIFS(It, Pt, -Pt.Z);
    Exit;
  end;
  if Flip then ExchangeStockAxes(Pt.X, Pt.Z);
  Beta := OptionD(P, 16);
  Alpha := OptionD(P, 92);
  Step := OptionD(P, 100);
  Gamma := OptionD(P, 108);
  Count := Max(1, OptionI(P, 80));
  U := Pt.X;
  V := Pt.Y;
  for I := 1 to Count do
  begin
    // Both updates use the previous pair.
    Wave := Sin((Cos(U) * Beta + U) * Alpha);
    NextV := Sin(Wave + (U - V) * Gamma) * Step + V;
    Wave := Sin((Cos(V) * Beta + V) * Alpha);
    U := Sin(Wave + (U + V) * Gamma) * Step + U;
    V := NextV;
  end;
  D := Sqrt(Sqr(U) + Sqr(V)) - Sqrt(Sqr(Extended(Pt.Y)) + Sqr(Extended(Pt.X)));
  Color := OptionD(P, 116);
  Trap := D;
  if Color <= 0 then Trap := Sqrt(Abs((Trap + 1) + 1));
  It^.Dfree1 := Abs(Trap * Color);
  FinishFoldIFS(It, Pt, D * Amplitude - Pt.Z);
end;

procedure NativeHelixIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  I, Count: Integer;
  Angle, Delta, SN, CS: Extended;
  A, B, D, Best: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 48, 72, 84);
  // Keep the helix axis in X and the cosine/sine axes in Y and Z.
  case OptionI(P, 88) of
    0: ;
    1: ExchangeStockAxes(Pt.X, Pt.Y);
  else
    ExchangeStockAxes(Pt.X, Pt.Z);
  end;
  Count := ((Int64(OptionI(P, 92)) - 1) and 15) + 1;
  Delta := Pi;
  if Count > 2 then Delta := 2 * (Delta / Count);
  Angle := Extended(Pt.X) * OptionD(P, 16);
  Best := PDouble(P)^;
  for I := 1 to Count do
  begin
    SinCosD(Angle, SN, CS);
    A := CS * OptionD(P, 32);
    B := SN * OptionD(P, 24);
    D := Sqrt(Sqr(Pt.Y - A) + Sqr(Pt.Z - B));
    if not (Best < D) then Best := D;
    Angle := Angle + Delta;
  end;
  Best := Best - OptionD(P, 80);
  if not Pt.Apply then Best := Best / Pt.Scale;
  It^.Rout := Best;
end;

procedure NativeHextgrid2IFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  K: PDouble;
  Pt: TStockShape;
  SavedY: Double;
  A, B, D: Extended;
begin
  P := It^.PVar;
  K := PDouble(P);
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  RotateStock(Pt.X, Pt.Y, Pt.Z, P, 80);
  A := Abs(Extended(NearestIFS(Pt.Y * K[1])) * K[0] + Pt.Y);
  SavedY := A;
  B := Extended(NearestIFS(Pt.X * K[4])) * K[3] + Extended(Pt.X) * K[2];
  D := A * K[1] + Abs(B);
  if SavedY >= D then D := SavedY;
  D := D - OptionD(P, 72);
  if not (SavedY >= D) then D := SavedY;
  D := Sqrt(Sqr(D) + Sqr(Extended(Pt.Z))) - OptionD(P, 16);
  FinishFoldIFS(It, Pt, D);
end;

// These shapes store both FSINCOS results as Doubles before rotating.
procedure ShapeFoldSinCos(Angle: Extended; out SN, CS: Double); inline;
var
  S, C: Extended;
begin
  SinCosD(Angle, S, C);
  SN := S;
  CS := C;
end;

function FoldSectionIFS(A, B: Double; P: Pointer; SaveSide: Boolean;
  out U, V: Extended): Double;
var
  K: PDouble;
  SN, CS: Double;
  Order, Index: Extended;
begin
  K := PDouble(P);
  Order := OptionI(P, 80);
  Index := (Extended(K[2]) - StockAngle(Extended(A), Extended(B))) * K[0] * Order;
  if SaveSide then
  begin
    // PolyPyra writes the side to a signed 32-bit integer for coloring.
    if (Index >= Low(Integer)) and (Index < High(Integer) + 0.5) then
      Result := Round(Index)
    else Result := Low(Integer);
  end
  else Result := NearestIFS(Index);
  {$if defined(CPUX86_64) and defined(WIN64) and not defined(MB3D_PORTABLE_DIFS)}
  SectorSinCos(Result, Result / Order * K[1], SN, CS);
  {$else}
  ShapeFoldSinCos(Result / Order * K[1], SN, CS);
  {$endif}
  U := Extended(A) * CS - Extended(B) * SN;
  V := Extended(A) * SN + Extended(B) * CS;
end;

procedure NativeKnotsIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  SN, CS, R, A, B: Double;
  Twist, U, V, D: Extended;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  Twist := OptionI(P, 88);
  Twist := OptionI(P, 84) + Twist / OptionI(P, 80);
  ShapeFoldSinCos(StockAngle(Extended(Pt.X), Extended(Pt.Y)) * Twist, SN, CS);
  R := Sqrt(Sqr(Extended(Pt.X)) + Sqr(Extended(Pt.Y))) - OptionD(P, 16);
  A := Extended(R) * CS + Extended(Pt.Z) * SN;
  B := Extended(R) * SN - Extended(Pt.Z) * CS;
  FoldSectionIFS(A, B, P, False, U, V);
  D := Sqrt(Sqr(U + OptionD(P, 96)) + Sqr(V)) - OptionD(P, 72);
  FinishFoldIFS(It, Pt, D);
end;

procedure NativePolyPyraIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Pt: TStockShape;
  SN, CS, Side, A, B: Double;
  U, V, D, Cut, Iteration: Extended;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  Side := FoldSectionIFS(Pt.X, Pt.Y, P, True, U, V);
  A := U + Abs(V * OptionD(P, 104));
  B := -(Extended(Pt.Z) + OptionD(P, 96));
  ShapeFoldSinCos(Extended(PDouble(P)[3]) * OptionD(P, 72), SN, CS);
  D := Extended(A) * SN + Extended(B) * CS;
  Cut := Abs(Extended(Pt.Z) - OptionD(P, 88)) - OptionD(P, 16);
  if Cut >= D then D := Cut;
  FinishFoldIFS(It, Pt, D);
  Iteration := It^.ItResultI;
  It^.Dfree1 := Abs(Iteration * OptionD(P, 112) +
    OptionD(P, 120) + Extended(Side) * OptionD(P, 128));
end;
