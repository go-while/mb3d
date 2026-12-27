// The separate koch-inspace scene uses this transform and logarithmic
// spiral together with the other dIFS shapes.
procedure NativeTransKochIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  SN, CS, Sub, U: Double;
begin
  P := It^.PVar;
  AddRotateIFS(x, y, z, P);
  SymmetricFoldIFS(x, y, PDouble(P)[2] - StockAngle(y, x), P);
  x := Abs(x);

  SN := OptionS(P, 76);
  CS := OptionS(P, 80);
  Sub := OptionD(P, 88);
  U := x * CS - z * SN;
  z := x * SN + z * CS;
  x := Abs(U - CS * Sub);
  U := x * CS + z * SN;
  z := z * CS - x * SN;
  x := Abs(U - SN * Sub);
  ScaleIFS(x, y, z, It, OptionD(P, 96));
  x := x - OptionD(P, 104);
  z := z - OptionD(P, 112);
end;

procedure NativelogspIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  K: PDouble;
  Pt: TStockShape;
  Radius, Tightness, SN, CS, Inv, U, R, T: Double;
begin
  P := It^.PVar;
  K := PDouble(P);
  Pt := StockShapePoint(x, y, z, It, 32, 64, 76);
  RotateStock(Pt.X, Pt.Y, Pt.Z, P, 96);
  Radius := OptionD(P, 72);
  Tightness := OptionD(P, 16);
  if OptionI(P, 68) < 0 then
  begin
    // A negative radius selects the Mobius transform. X add is used twice.
    Inv := 1 / (Sqr(Pt.X + 1) + Sqr(Pt.Y));
    U := (Sqr(Pt.X) + Sqr(Pt.Y) - 1) * Inv + OptionD(P, 64);
    Pt.X := -(Pt.Y + Pt.Y) * Inv;
    Pt.Y := U;
    SN := OptionS(P, 132);
    CS := OptionS(P, 136);
    U := Pt.X * CS + Pt.Y * SN;
    Pt.Y := Pt.X * SN - Pt.Y * CS;
    Pt.X := U;
  end;

  R := Sqrt(Sqr(Pt.X) + Sqr(Pt.Y));
  case OptionI(P, 92) of
    1: T := Tightness / R;
    2: T := -Sqr(Tightness * Math.Log2(R));
    3: begin
         T := Tightness * Math.Log2(R);
         if T < 0 then T := -1 / (Abs(T) + K[1])
         else T := 1 / (Abs(T) + K[1]);
       end;
  else
    T := Tightness * Math.Log2(R);
  end;
  T := T + StockAngle(Pt.X, Pt.Y) * K[0] * OptionI(P, 80);
  R := Abs(NearestIFS(T) - T) * OptionD(P, 88) + Sqr(Pt.Z);
  FinishSolidIFS(It, Pt, Sqrt(R) - Abs(Radius));
end;
