procedure NativeSphereFolding2(var x, y, z, w: Double; It: TPIteration3D);
var
  R, Scale: Extended;
begin
  R := It^.Rout;
  if R >= OptionD(It^.PVar, 16) then Exit;
  R := Sqrt(R);
  Scale := (OptionD(It^.PVar, 24) - R) / R;
  x := x * Scale;
  y := y * Scale;
  z := z * Scale;
end;

function BranchNearest(V: Extended): Extended; inline;
begin
  // FRNDINT keeps the sign of zero and works beyond the Int64 range.
  Result := V;
  if Abs(V) < 9223372036854775808.0 then
  begin
    Result := Round(V);
    if Result = 0 then Result := V * 0.0;
  end;
end;

{$push}
{$asmmode intel}
// FPATAN keeps more than 53 bits even at the worker's arithmetic
// precision. Rounding its angle before FCOS can reverse the sign at
// a pole. The first subtraction, if needed, rounds in the stock order.
function PolygonCosine(A, B: Double; K: PDouble; Sides: Double): Double;
var
  HalfSector, Step, Limit, Value: Double;
  SavedCW, TargetCW: Word;
begin
  HalfSector := K^ / Sides;
  Step := HalfSector + HalfSector;
  if Step <= 0 then Exit(NaN);
  Limit := 64 * Step;
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    fld A; fld B; fpatan; fabs
    fcom Limit; fnstsw ax; test ah,$41; jnz @Reduce
    // Avoid unbounded subtraction when the sector is very small.
    fld st(0); fdiv Step; frndint; fmul Step; fsubp
    jmp @Cosine
  @Reduce:
    fcom HalfSector; fnstsw ax; test ah,$41; jnz @Cosine
    fsub Step; jmp @Reduce
  @Cosine:
    fcos; fstp Value
    fnclex; fldcw SavedCW
  end ['rax'];
  Result := Value;
end;

// Subtract from the stored constant before rounding the angle to Double.
// The sign of this small difference selects the next iteration's quadrant.
function BisphericalAngle(Denom, Delta, OriginAngle: Double): Double;
var
  Value: Double;
  SavedCW, TargetCW: Word;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    fld Denom; fmul st(0),st(0); fld Delta; fmul st(0),st(0)
    fsubp; fsqrt; fld Delta; fpatan; fsubr OriginAngle; fstp Value
    fnclex; fldcw SavedCW
  end;
  Result := Value;
end;
{$pop}

procedure NativeBPolygonFromCircle(var x, y, z, w: Double; It: TPIteration3D);
var
  Scale: Extended;
begin
  Scale := PolygonCosine(z, y, It^.PVar, OptionD(It^.PVar, 16));
  y := y * Scale;
  z := z * Scale;
end;

procedure NativeBPolygonToCircle(var x, y, z, w: Double; It: TPIteration3D);
var
  Scale: Extended;
begin
  Scale := 1 / PolygonCosine(z, y, It^.PVar, OptionD(It^.PVar, 16));
  y := y * Scale;
  z := z * Scale;
end;

procedure NativeBPolyhedronFromSphere(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  SavedScale, SavedY, SavedZ: Double;
  Scale, U, V, Radius: Extended;
begin
  P := It^.PVar;
  Scale := PolygonCosine(z, y, P, OptionD(P, 16));
  SavedScale := Scale;
  U := Scale * y;
  V := Extended(SavedScale) * z;
  SavedY := U;
  SavedZ := V;
  Radius := Sqrt(Sqr(U) + Sqr(V));
  Scale := PolygonCosine(Radius, x, P, OptionD(P, 24));
  y := Scale * SavedY;
  z := Scale * SavedZ;
  x := Scale * x;
end;

procedure NativeBPolyhedronToSphere(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Radius, Scale: Extended;
begin
  P := It^.PVar;
  Radius := Sqrt(Sqr(Extended(z)) + Sqr(Extended(y)));
  Scale := 1 / PolygonCosine(Radius, x, P, OptionD(P, 24));
  x := Scale * x;
  y := Scale * y;
  z := Scale * z;
  NativeBPolygonToCircle(x, y, z, w, It);
end;

procedure NativeKaliDucks(var x, y, z, w: Double; It: TPIteration3D);
var
  MinR, Scale: Extended;
begin
  MinR := OptionD(It^.PVar, 24);
  if MinR > It^.Rout then Scale := 1 / Sqr(MinR)
  else Scale := Extended(OptionD(It^.PVar, 16)) / It^.Rout;
  x := Abs(x) * Scale + It^.J1;
  y := Abs(y) * Scale + It^.J2;
  z := Abs(z) * Scale + It^.J3;
end;

type
  THopalongKind = (hkRoot, hkReciprocal, hkAngle);

procedure ApplyHopalong(var x, y, z: Double; P: Pointer; Kind: THopalongKind);
var
  Alpha, BetaX, D, Step, NextY: Extended;
begin
  Alpha := OptionD(P, 24);
  BetaX := Extended(x) * OptionD(P, 32);
  D := BetaX - Extended(z) * OptionD(P, 40) + OptionD(P, 48);
  if Kind = hkAngle then Step := ArcTan(D)
  else
  begin
    Step := Sqrt(Abs(D));
    if D < 0 then Step := -Step;
    if (Kind = hkReciprocal) and not (Abs(D) < 1) then Step := 1 / Step;
  end;
  NextY := (Alpha - x) * OptionD(P, 16);
  z := (Alpha * y - BetaX) * OptionD(P, 56) + z;
  x := Step + y;
  y := NextY;
end;

procedure Nativehopalong(var x, y, z, w: Double; It: TPIteration3D);
begin
  ApplyHopalong(x, y, z, It^.PVar, hkRoot);
end;

procedure Nativehopalm1(var x, y, z, w: Double; It: TPIteration3D);
begin
  ApplyHopalong(x, y, z, It^.PVar, hkReciprocal);
end;

procedure Nativehopalm2(var x, y, z, w: Double; It: TPIteration3D);
begin
  ApplyHopalong(x, y, z, It^.PVar, hkAngle);
end;

procedure NativeBSkewXmaxV1(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  A, Pixel, Radius: Extended;
  SkewX, SkewPixel: Double;
begin
  P := It^.PVar;
  A := Abs(x);
  Pixel := Abs(It^.J1);
  SkewX := (A - OptionD(P, 16)) * (OptionD(P, 32) - A) * OptionD(P, 24);
  SkewPixel := Pixel * (Pixel + OptionD(P, 64)) * OptionD(P, 72);
  Radius := Sqrt(Sqr(Extended(y)) + Sqr(Extended(z)));
  x := -(Radius * OptionD(P, 48) + SkewX + SkewPixel) + x;
end;

function BranchAxis(var x, y, z, w: Double; Index: Integer): PDouble; inline;
begin
  case Index and 3 of
    0: Result := @x;
    1: Result := @y;
    2: Result := @z;
  else
    Result := @w;
  end;
end;

function ApproximateSine(V: Extended; P: Pointer; Offset: PtrUInt): Extended;
var
  K: PDouble;
  Flip: Boolean;
begin
  K := PDouble(P);
  V := (V - OptionS(P, Offset)) * OptionS(P, Offset + 4) * K[0];
  V := V - BranchNearest(V - OptionD(P, 8));
  V := V + V;
  Flip := V > 1;
  if Flip then V := 2 - V;
  V := V * Pi;
  if V >= K[1] then
  begin
    V := V - Pi;
    Flip := not Flip;
  end;
  V := V - Sqr(V) * V * K[2];
  if Flip then V := -V;
  Result := V * OptionS(P, Offset + 8) + OptionS(P, Offset + 12);
end;

procedure NativeSinApprox(var x, y, z, w: Double; It: TPIteration3D);
var
  Axis: PDouble;
begin
  Axis := BranchAxis(x, y, z, w, OptionI(It^.PVar, 12));
  Axis^ := ApproximateSine(Axis^, It^.PVar, 16);
end;

procedure NativePlusSinApp(var x, y, z, w: Double; It: TPIteration3D);
var
  Src, Dest: PDouble;
begin
  Src := BranchAxis(x, y, z, w, OptionI(It^.PVar, 16));
  Dest := BranchAxis(x, y, z, w, OptionI(It^.PVar, 12));
  Dest^ := ApproximateSine(Src^, It^.PVar, 20) + Dest^;
end;

procedure Nativengon2(var x, y, z, w: Double; It: TPIteration3D);
var
  K: PDouble;
  ShiftX, ShiftY: Double;
  A, B, Order, Shift, Index, Sector, SN, CS: Extended;
  Side: Integer;
begin
  K := It^.PVar;
  Order := OptionD(K, 16);
  Shift := OptionD(K, 24);
  ShiftX := OptionD(K, 32);
  ShiftY := OptionD(K, 40);
  A := Extended(x) + ShiftX;
  B := Extended(y) + ShiftY;
  x := A;
  y := B;
  Index := (StockAngle(B, A) + (OptionD(K, 48) + Shift) * K[1]) / K[0] * Order;
  if (Index >= Low(Integer)) and (Index < High(Integer) + 0.5) then
    Side := Round(Index)
  else Side := Low(Integer);
  Sector := Side;
  Math.SinCos(-Sector / Order * K[0] + Shift * K[1], SN, CS);
  A := y * CS + x * SN;
  if not Odd(Side) then A := -A;
  B := Sqrt(Sqr(Extended(y)) + Sqr(Extended(x))) / Order * K[0];
  y := B - ShiftY;
  x := A - ShiftX;
end;

function BenesiFactor(Ratio: Extended): Extended; inline;
begin
  if not (Ratio < 1) then Ratio := 1 / Ratio;
  Result := Sqrt(Ratio + 1);
end;

procedure NativeBenesiSpheric(var x, y, z, w: Double; It: TPIteration3D);
var
  YY, ZZ, Scale: Extended;
  SavedYY, SavedZZ, ScaleX, ScaleYZ: Double;
begin
  YY := Sqr(Extended(y));
  ZZ := Sqr(Extended(z));
  SavedYY := YY;
  SavedZZ := ZZ;
  ScaleYZ := BenesiFactor(YY / ZZ);
  Scale := BenesiFactor((Extended(SavedYY) + SavedZZ) / Sqr(Extended(x)))
    * OptionD(It^.PVar, 16);
  ScaleYZ := Scale * ScaleYZ;
  ScaleX := Scale;
  x := x * ScaleX;
  y := y * ScaleYZ;
  z := z * ScaleYZ;
end;

procedure NativeBenesiUnSpheric(var x, y, z, w: Double; It: TPIteration3D);
var
  Scale, U, V: Extended;
  SavedYY, SavedScale: Double;
begin
  Scale := 1 / BenesiFactor(Sqr(Extended(y)) / Sqr(Extended(z)));
  U := Scale * y;
  V := Scale * z;
  y := U;
  z := V;
  SavedYY := Sqr(U);
  Scale := 1 / BenesiFactor((Sqr(V) + SavedYY) / Sqr(Extended(x)));
  SavedScale := Scale * OptionD(It^.PVar, 16);
  x := x * SavedScale;
  y := y * SavedScale;
  z := z * SavedScale;
end;

procedure Nativesphereinv(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  A, B, C, R, Inner, Scale: Extended;
  Mode: Integer;
begin
  P := It^.PVar;
  A := Extended(x) + OptionD(P, 16);
  B := Extended(y) + OptionD(P, 24);
  C := Extended(z) + OptionD(P, 32);
  R := (Sqr(A) + Sqr(B) + Sqr(C)) * OptionD(P, 40);
  Mode := OptionI(P, 60);
  if (Mode <> 0) and not (R < 1) then Exit;
  Inner := OptionD(P, 48);
  if R > Inner then Scale := 1 / R
  else if Mode = 2 then Scale := 1 / (-R + Inner + Inner)
  else Scale := OptionD(P, 56);
  x := A * Scale - OptionD(P, 16);
  y := B * Scale - OptionD(P, 24);
  z := C * Scale - OptionD(P, 32);
end;

procedure Nativeboxtiling(var x, y, z, w: Double; It: TPIteration3D);

  procedure Tile(var V: Double; Size: Extended);
  begin
    if (Size = 0) or IsNaN(Size) then Exit;
    V := V - BranchNearest(V / Size) * Size;
  end;

begin
  Tile(w, OptionD(It^.PVar, 40));
  Tile(z, OptionD(It^.PVar, 32));
  Tile(y, OptionD(It^.PVar, 24));
  Tile(x, OptionD(It^.PVar, 16));
end;

procedure Nativecylripple(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  A, B, C, Radius, Angle, Longitudinal, Transverse: Extended;
  SavedRadius, SavedAngle: Double;

  function Wave(Phase: Extended; Amplitude: Double): Extended;
  begin
    if (Abs(Phase) < 9223372036854775808.0) or IsInfinite(Phase) then
      Phase := Sin(Phase);
    Result := Phase * Amplitude;
  end;

begin
  P := It^.PVar;
  A := x;
  B := y;
  C := z;
  OperatorRotation(A, B, C, P, False);
  x := A;
  y := B;
  z := C;
  // A flag of one selects the rotated coordinates for that wave.
  if OptionI(P, 80) = 1 then
    Radius := Sqrt(Sqr(Extended(x)) + Sqr(Extended(y)))
  else
    Radius := Sqrt(Sqr(Extended(It^.J1)) + Sqr(Extended(It^.J2)));
  SavedRadius := Radius;
  Longitudinal := Wave(Radius * OptionD(P, 52), OptionD(P, 60));
  if OptionI(P, 84) = 1 then Angle := StockAngle(y, x)
  else Angle := StockAngle(It^.J2, It^.J1);
  SavedAngle := Angle;
  Transverse := Wave(Angle * OptionD(P, 68), OptionD(P, 76));
  SavedRadius := (Longitudinal + (Transverse + 1)) * SavedRadius;
  x := SavedRadius * Cos(Extended(SavedAngle));
  y := SavedRadius * Sin(Extended(SavedAngle));
  A := x;
  B := y;
  C := z;
  OperatorRotation(A, B, C, P, True);
  x := A;
  y := B;
  z := C;
end;

procedure Nativeinvbisp(var x, y, z, w: Double; It: TPIteration3D);
const
  Log2E = 1.44269504088896340736;
var
  Scale, R2, TwiceZ, Ratio: Extended;
  SavedR2, Denom, Delta, SavedZ: Double;
begin
  Scale := OptionD(It^.PVar, 16);
  R2 := Sqr(Extended(x)) + (Sqr(Extended(y)) + Sqr(Extended(z)));
  SavedR2 := R2;
  TwiceZ := Scale * z;
  TwiceZ := TwiceZ + TwiceZ;
  Denom := Sqrt(Abs(Sqr(R2 + Sqr(Scale)) - Sqr(TwiceZ)));
  Delta := SavedR2 - Sqr(Scale);
  SavedZ := TwiceZ;
  z := StockAngle(y, x);
  x := BisphericalAngle(Denom, Delta, PDouble(It^.PVar)^);
  Ratio := Extended(SavedZ) / Denom;
  // The stock multiplier for FYL2X is log2(e).
  y := Log2E * Math.Log2(Ratio + Sqrt(Sqr(Ratio) + 1));
end;

procedure Nativeinvtorical(var x, y, z, w: Double; It: TPIteration3D);
var
  Radius: Extended;
begin
  Radius := Abs(-Extended(x) + OptionD(It^.PVar, 16)) * Abs(Cos(Extended(y)));
  x := Radius;
  y := Radius * Tan(Extended(y));
end;

procedure NativeDonutTransform(var x, y, z, w: Double; It: TPIteration3D);
var
  Offset, ROffset, Order: Extended;

  procedure Donut(var A, B, C, D: Double);
  var
    Angle, SavedRadius, Radial: Single;
    Radius, SN, CS, Phase, Delta: Extended;
  begin
    // Both radii are rounded independently from the full precision length.
    Angle := StockAngle(A, B) * Order;
    Radius := Sqrt(Sqr(Extended(A)) + Sqr(Extended(B)));
    SavedRadius := Radius;
    Radial := Radius - Offset;
    Phase := Angle;
    Delta := Radial;
    Math.SinCos(Phase, SN, CS);
    B := CS * SavedRadius - ROffset;
    A := SN * SavedRadius - ROffset;
    D := Sqr(Extended(C)) - ROffset + Sqr(Delta);
    C := C - ROffset;
  end;

begin
  Offset := OptionD(It^.PVar, 16);
  ROffset := OptionD(It^.PVar, 24);
  Order := OptionD(It^.PVar, 32);
  Donut(x, y, z, w);
  Donut(It^.J1, It^.J2, It^.J3, ExtIteration(It)^.J4);
end;
