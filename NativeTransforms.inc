procedure SwapTransformValues(var A, B: Double); inline;
var T: Double;
begin
  T := A;
  A := B;
  B := T;
end;

procedure NativeAbsY(var x, y, z, w: Double; It: TPIteration3D);
var FixY: Double;
begin
  FixY := OptionD(It^.PVar, 16);
  y := Abs(y + FixY) - FixY;
end;

procedure NativeRotate(var x, y, z, w: Double; It: TPIteration3D);
begin
  RotateStock(x, y, z, It^.PVar, 12);
end;

procedure NativeRotateC(var x, y, z, w: Double; It: TPIteration3D);
begin
  RotateStock(It^.J1, It^.J2, It^.J3, It^.PVar, 12);
end;

procedure NativeFlipXYc(var x, y, z, w: Double; It: TPIteration3D);
begin
  if OptionI(It^.PVar, 12) <> 0 then SwapTransformValues(It^.J1, It^.J2);
  SwapTransformValues(x, y);
end;

procedure NativeJuliaSets(var x, y, z, w: Double; It: TPIteration3D);
var Separation, InvSep, Factor: Double;

  procedure SplitAxis(C: Double; var V, J: Double);
  var Scaled, Cell: Double;
  begin
    Scaled := C * InvSep;
    Cell := Scaled;
    // At 2^52 and above every finite Double is already integral.
    if Abs(Scaled) < 4503599627370496.0 then
    begin
      Cell := Round(Scaled);
      if Cell = 0 then Cell := Scaled * 0.0;  // Preserve the sign of zero.
    end;
    J := Cell * Factor;
    V := (Scaled - Cell) * Separation;
  end;

begin
  Separation := OptionD(It^.PVar, 16);
  InvSep := 1.0 / Separation;
  Factor := OptionD(It^.PVar, 24);
  SplitAxis(It^.C1, x, It^.J1);
  SplitAxis(It^.C2, y, It^.J2);
  SplitAxis(It^.C3, z, It^.J3);
end;

procedure NativeUpdateC2(var x, y, z, w: Double; It: TPIteration3D);
var Scale, AddX, AddY, AddZ: Double;
begin
  RotateStock(x, y, z, It^.PVar, 12);
  Scale := OptionD(It^.PVar, 52);
  AddX := OptionD(It^.PVar, 60);
  AddY := OptionD(It^.PVar, 68);
  AddZ := OptionD(It^.PVar, 76);
  x := x * Scale + AddX;
  y := y * Scale + AddY;
  z := z * Scale + AddZ;
  w := w * Scale;
  // The stock formula keeps the smaller component in J.
  if It^.J1 >= x then SwapTransformValues(x, It^.J1);
  if It^.J2 >= y then SwapTransformValues(y, It^.J2);
  if It^.J3 >= z then SwapTransformValues(z, It^.J3);
  RotateStock(x, y, z, It^.PVar, 12, True);
  x := x - AddX;
  y := y - AddY;
  z := z - AddZ;
end;

procedure NativePartlyJuliaRoff(var x, y, z, w: Double; It: TPIteration3D);
var DX, DY, DZ, R, Radius, MinR, Scale: Double;
begin
  DX := It^.C1 - OptionD(It^.PVar, 16);
  DY := It^.C2 - OptionD(It^.PVar, 24);
  DZ := It^.C3 - OptionD(It^.PVar, 32);
  Radius := OptionD(It^.PVar, 40);
  R := Sqrt(Sqr(DX) + Sqr(DY) + Sqr(DZ));
  if R > Radius then
  begin
    MinR := PDouble(It^.PVar)^;  // Stock constant 1e-10.
    Scale := (R - Radius) / Max(R, MinR);
    It^.J3 := DZ * Scale + It^.J3;
    It^.J2 := DY * Scale + It^.J2;
    It^.J1 := DX * Scale + It^.J1;
  end;
end;

procedure NativeSphereFolding1(var x, y, z, w: Double; It: TPIteration3D);
var R, Fold, Scale: Double;
begin
  R := It^.Rout;
  if R >= OptionD(It^.PVar, 16) then Fold := OptionD(It^.PVar, 24)
  else if R >= OptionD(It^.PVar, 32) then Exit
  else Fold := OptionD(It^.PVar, 40);
  Scale := (Fold - R) / R;
  x := x * Scale;
  y := y * Scale;
  z := z * Scale;
end;

procedure NativeScaling(var x, y, z, w: Double; It: TPIteration3D);
var Scale: Double;
begin
  Scale := OptionD(It^.PVar, 16);
  x := x * Scale;
  y := y * Scale;
  z := z * Scale;
  w := w * Scale;
end;

procedure NativeFoldingOct(var x, y, z, w: Double; It: TPIteration3D);
begin
  x := Abs(x);
  y := Abs(y);
  z := Abs(z);
  if not (x > y) then SwapTransformValues(x, y);
  if not (x > z) then SwapTransformValues(x, z);
  if not (y > z) then SwapTransformValues(y, z);
end;
