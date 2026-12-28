procedure NativeBenesi3Pow2(var x, y, z, w: Double; It: TPIteration3D);
var
  YY, ZZ, R2, R, NewX, Factor, YZ: Extended;
begin
  ZZ := Sqr(Extended(z));
  YY := Sqr(Extended(y));
  R2 := ZZ + YY;
  R := Sqrt(R2);
  NewX := Sqr(Extended(x)) - R2;
  // The byte test uses the sign bit of J1, including negative zero.
  if not (R >= x) and (PInt64(@It^.J1)^ >= 0) then NewX := -NewX;
  Factor := (-2 / R) * Abs(x);
  YZ := (y * Factor) * z;
  x := NewX + It^.J1;
  y := (YY - ZZ) * Factor + It^.J2;
  z := YZ + YZ + It^.J3;
end;

procedure NativeIdesFormula(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  XX, YY, ZZ: Extended;
begin
  P := It^.PVar;
  XX := Sqr(Extended(x));
  YY := Sqr(Extended(y));
  ZZ := Sqr(Extended(z));
  y := Extended(x) * y * z * OptionD(P, 24) + It^.J2;
  x := XX * OptionD(P, 16) - (ZZ + YY) * OptionD(P, 40) + It^.J1;
  z := ZZ * OptionD(P, 32) - (XX + YY) * OptionD(P, 48) + It^.J3;
end;

// Each SSE2 lane iterates a separate complex value. The original implements
// powers 2..9 with a fixed sequence of squares and multiplies.
procedure KaliPowerLane(var Re, Im: Double; CRe, CIm: Double; Power: Integer);
var
  BaseRe, BaseIm: Double;
  HalfPower: Cardinal;

  procedure Square;
  var
    Product: Double;
  begin
    Product := Im * Re;
    Re := Sqr(Re) - Sqr(Im);
    Im := Product + Product;
  end;

  procedure Multiply;
  var
    NewIm: Double;
  begin
    NewIm := Im * BaseRe + Re * BaseIm;
    Re := Re * BaseRe - Im * BaseIm;
    Im := NewIm;
  end;

begin
  BaseRe := Re;
  BaseIm := Im;
  Square;
  HalfPower := Cardinal(Power) shr 1;
  if HalfPower = 3 then Multiply;
  if HalfPower >= 2 then Square;
  if HalfPower >= 4 then Square;
  if Odd(Power) then Multiply;
  Im := Im + CIm;
  Re := Re + CRe;
end;

procedure NativeKaliLinCombSSE2sm(var x, y, z, w: Double; It: TPIteration3D);
var
  Power: Integer;
  SumRe, SumIm, Norm, Factor: Double;
begin
  if It^.bFirstIt = 0 then
  begin
    Inc(It^.bFirstIt);
    It^.Dfree1 := x;
    It^.Dfree2 := y;
    It^.Deriv2 := z;
    It^.Deriv3 := z;
    z := 0;
  end;
  Power := OptionI(It^.PVar, 12);
  KaliPowerLane(It^.Deriv2, It^.Dfree1, It^.J3, It^.J1, Power);
  KaliPowerLane(It^.Deriv3, It^.Dfree2, It^.J3, It^.J2, Power);
  SumRe := It^.Deriv3 + It^.Deriv2;
  SumIm := It^.Dfree2 + It^.Dfree1;
  Norm := (Sqr(It^.Deriv2) + Sqr(It^.Dfree1)) +
          (Sqr(It^.Deriv3) + Sqr(It^.Dfree2));
  Factor := Sqrt(Norm * OptionD(It^.PVar, 8) /
    (Sqr(SumIm) + Sqr(SumRe) + PDouble(It^.PVar)^));
  x := SumRe * Factor;
  y := SumIm * Factor;
  StoreFormulaXMM(It, Factor, Factor, Sqr(It^.Dfree1), Sqr(It^.Dfree2));
end;

procedure NativePseudoXDB(var x, y, z, w: Double; It: TPIteration3D);
var
  XX, YY, R2, ZAbs, Scale, XY: Extended;
begin
  YY := Sqr(Extended(y));
  XX := Sqr(Extended(x));
  R2 := XX + YY;
  ZAbs := Abs(z);
  z := (Sqr(ZAbs) - R2) * OptionD(It^.PVar, 16) + It^.J3;
  Scale := (ZAbs + ZAbs) / Sqrt(R2);
  XY := Scale * x * y;
  y := XY + XY + It^.J2;
  x := (XX - YY) * Scale + It^.J1;
end;

procedure NativeQuadrat3D(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  XX, YY, R2, Factor, XY: Extended;
begin
  P := It^.PVar;
  XX := Sqr(Extended(x));
  YY := Sqr(Extended(y));
  R2 := XX + (YY + OptionD(P, 40));
  if R2 < 0 then
  begin
    x := 0;
    y := 0;
    z := 0;
  end
  else if not (R2 > 0) then
  begin
    // Both zero and unordered comparisons select the Julia vector.
    x := It^.J1;
    y := It^.J2;
    z := It^.J3;
  end
  else
  begin
    Factor := OptionD(P, 48) - Sqr(Extended(z)) / R2;
    XY := Extended(x) * y;
    x := (XX - YY) * OptionD(P, 16) * Factor + It^.J1;
    y := XY * OptionD(P, 24) * Factor + It^.J2;
    z := z * Sqrt(R2) * OptionD(P, 32) + It^.J3;
  end;
end;

procedure NativeRiemann2(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  K: PDouble;
  A, B, C, R, Factor, Exponent: Extended;
  SavedR, S, T, Weight: Double;

  function Fold(V, Shift: Double): Double;
  {$if defined(CPUX86_64) and defined(WIN64)}
  var
    Scale, OffsetValue, Folded: Double;
    SavedCW, TargetCW: Word;
  begin
    // Win64 Extended is Double. Keep the angle on the x87 stack through
    // FSIN, as rounding it first loses precision when 1 - Factor is small.
    Scale := K[0];
    OffsetValue := OptionD(P, 100);
    {$push}
    {$asmmode intel}
    asm
      mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
      fld V
      fmul Scale
      fadd Shift
      fsin
      fabs
      fadd OffsetValue
      fabs
      fstp Folded
      fnclex; fldcw SavedCW
    end;
    {$pop}
    Result := Folded;
  end;
  {$else}
  var
    Angle: Extended;
  begin
    Angle := Extended(V) * K[0] + Shift;
    if (Abs(Angle) < 9223372036854775808.0) or IsInfinite(Angle) then
      Angle := Sin(Angle);
    Result := Abs(Abs(Angle) + OptionD(P, 100));
  end;
  {$endif}

  {$if defined(CPUX86_64) and defined(WIN64)}
  function ShiftRadius(Value, Multiplier, Power, Shift: Double): Double;
  var
    Radius: Double;
    SavedCW, TargetCW: Word;
  begin
    // Keep FYL2X and its single FPREM reduction in the original order.
    {$push}
    {$asmmode intel}
    asm
      mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
      fld Multiplier; fmul Power; fld Value; fabs; fyl2x
      fld1; fld st(1); fprem; f2xm1; faddp st(1),st(0)
      fscale; fstp st(1); fadd Shift; fstp Radius
      fnclex; fldcw SavedCW
    end;
    {$pop}
    Result := Radius;
  end;
  {$endif}

begin
  P := It^.PVar;
  K := PDouble(P);
  A := x;
  B := y;
  C := z;
  OperatorRotation(A, B, C, P, False);
  x := A;
  y := B;
  z := C;
  R := Sqrt(Sqr(Extended(x)) + (Sqr(Extended(y)) + Sqr(Extended(z))));
  SavedR := R;
  Factor := OptionD(P, 52) / R;
  x := x * Factor;
  y := y * Factor;
  z := z * Factor;
  Factor := 1 - Extended(x);
  if OptionD(P, 108) >= Factor then Factor := 1 else Factor := 1 / Factor;
  S := z * Factor;
  T := y * Factor;
  Weight := Sqr(Extended(S)) + Sqr(Extended(T)) + 1;
  S := Fold(S, OptionD(P, 76));
  T := Fold(T, OptionD(P, 84));
  {$if defined(CPUX86_64) and defined(WIN64)}
  SavedR := ShiftRadius(SavedR, Weight, OptionD(P, 60), OptionD(P, 68));
  {$else}
  // The x87 power uses a logarithm and a fractional remainder. An infinite
  // logarithmic product has an undefined remainder.
  Exponent := Ln(Abs(Extended(SavedR))) * (Extended(Weight) * OptionD(P, 60));
  if IsInfinite(Exponent) then SavedR := NaN
  else SavedR := Exp(Exponent) + OptionD(P, 68);
  {$endif}
  Factor := K[1] / (Sqr(Extended(S)) + Sqr(Extended(T)) + 1);
  Weight := Factor;
  z := Extended(SavedR) * S * Weight;
  y := Extended(SavedR) * T * Weight;
  x := (1 - Factor) * SavedR + OptionD(P, 92);
end;

procedure NativeTrifoxComplexAngles(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  RadiusPower, AnglePower: Integer;
  R, Base, A, B, U, V, Temp, Product, Scale: Extended;
  SinU, CosU, SinV, CosV: Extended;
begin
  P := It^.PVar;
  RadiusPower := OptionI(P, 12);
  AnglePower := OptionI(P, 28);
  if (RadiusPower <= 0) or (AnglePower <= 0) then
    raise ERangeError.Create('TrifoxComplexAngles requires positive integer powers');
  R := 1;
  Base := Sqrt(Extended(It^.Rout));
  while RadiusPower > 0 do
  begin
    if Odd(RadiusPower) then R := R * Base;
    RadiusPower := RadiusPower shr 1;
    if RadiusPower <> 0 then Base := Sqr(Base);
  end;

  Scale := OptionS(P, 16);
  B := StockAngle(z, Sqrt(Sqr(x) + Sqr(y))) * Scale;
  A := StockAngle(y, x) * Scale;
  if OptionI(P, 24) <> 0 then
  begin
    Temp := A;
    A := B;
    B := Temp;
  end;
  if OptionI(P, 32) <> 0 then
  begin
    Scale := 1 / (Sqr(B) + Sqr(A) + OptionS(P, 36));
    B := B * Scale;
    A := A * Scale;
  end;

  U := 1;
  V := 0;
  while AnglePower > 0 do
  begin
    if Odd(AnglePower) then
    begin
      Temp := U * A - V * B;
      V := V * A + U * B;
      U := Temp;
    end;
    AnglePower := AnglePower shr 1;
    if AnglePower <> 0 then
    begin
      Product := B * A;
      A := Sqr(A) - Sqr(B);
      B := Product + Product;
    end;
  end;
  Scale := OptionS(P, 20);
  SinCosD(U * Scale, SinU, CosU);
  SinCosD(V * Scale, SinV, CosV);
  // The stock stack sends the first angle's sine to Z.
  x := CosV * CosU * R + It^.J1;
  z := SinU * R * OptionS(P, 40) + It^.J3;
  y := (CosU * SinV) * R + It^.J2;
end;
