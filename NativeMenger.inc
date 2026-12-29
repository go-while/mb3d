procedure ExchangeStockAxes(var A, B: Double); inline;
var
  T: Double;
begin
  T := A;
  A := B;
  B := T;
end;

procedure FinishMenger(var x, y, z, w: Double; P: Pointer; FoldZ: Boolean); inline;
var
  Scale, OffsetZ: Double;
begin
  RotateStock(x, y, z, P, 80);
  Scale := OptionD(P, 16);
  w := w * Scale;
  x := x * Scale - (Scale - 1) * OptionD(P, 24);
  y := y * Scale - (Scale - 1) * OptionD(P, 32);
  z := z * Scale;
  OffsetZ := (Scale - 1) * OptionD(P, 40);
  if not FoldZ or (z >= OffsetZ * 0.5) then z := z - OffsetZ;
end;

{$if defined(CPUX86_64) and defined(WIN64) and not defined(MB3D_PORTABLE_ROTATE)}
{$push}
{$asmmode intel}
procedure SortMengerAxes(var X, Y, Z: Double); assembler; nostackframe;
asm
  // MINSD and MAXSD return their source on ties and unordered inputs.
  // Use opposite operand orders so each axis keeps its bits in both cases.
  movsd xmm0,[rcx]
  movsd xmm1,[rdx]
  movsd xmm2,[r8]
  movapd xmm3,xmm1
  maxsd xmm1,xmm0
  minsd xmm0,xmm3
  movapd xmm3,xmm2
  maxsd xmm2,xmm1
  minsd xmm1,xmm3
  movapd xmm3,xmm1
  maxsd xmm1,xmm0
  minsd xmm0,xmm3
  movsd [rcx],xmm2
  movsd [rdx],xmm1
  movsd [r8],xmm0
end;
{$pop}
{$endif}

procedure NativeMenger3(var x, y, z, w: Double; It: TPIteration3D);
begin
  x := Abs(x);
  y := Abs(y);
  z := Abs(z);
  RotateStock(x, y, z, It^.PVar, 44);
  {$if defined(CPUX86_64) and defined(WIN64) and not defined(MB3D_PORTABLE_ROTATE)}
  if (PByte(@y) = PByte(@x) + 8) and (PByte(@z) = PByte(@y) + 8) then
    SortMengerAxes(x, y, z)
  else
  {$endif}
  begin
    if x < y then ExchangeStockAxes(x, y);
    if x < z then ExchangeStockAxes(x, z);
    if y < z then ExchangeStockAxes(y, z);
  end;
  FinishMenger(x, y, z, w, It^.PVar, True);
end;

procedure SierpFold(var A, B: Double); inline;
var
  T: Double;
begin
  if -A >= B then
  begin
    T := -A;
    A := -B;
    B := T;
  end;
end;

procedure NativeSierpHilbert(var x, y, z, w: Double; It: TPIteration3D);
var
  Edge: Double;
begin
  RotateStock(x, y, z, It^.PVar, 44);
  SierpFold(x, y);
  SierpFold(x, z);
  SierpFold(y, z);
  Edge := OptionD(It^.PVar, 120);
  if Edge > 0 then y := Edge - Abs(Edge - y);
  Edge := OptionD(It^.PVar, 128);
  if Edge > 0 then x := Edge - Abs(Edge - x);
  FinishMenger(x, y, z, w, It^.PVar, False);
end;

procedure NativeMsltoeSym2(var x, y, z, w: Double; It: TPIteration3D);
var
  XX, YY, Factor, XY: Double;
begin
  // Both comparisons include ties in the stock formula.
  if Abs(y) <= Abs(z) then ExchangeStockAxes(y, z);
  if y >= z then x := -x;
  Factor := 1 - Sqr(z) / It^.Rout;
  XX := Sqr(x);
  YY := Sqr(y);
  XY := (Factor * x) * y;
  x := (XX - YY) * Factor + It^.J1;
  z := z * Sqrt(XX + YY);
  z := z + z;
  y := (XY + XY) * OptionD(It^.PVar, 16) + It^.J2;
end;

procedure NativeGeneralQuat(var x, y, z, w: Double; It: TPIteration3D);
var
  Q: array[0..3] of Double;

  procedure AddTerm(Distance: PtrUInt; Term: Double);
  var
    Target: Int64;
    Index: Integer;
  begin
    Target := OptionI(It^.PVar, Distance);
    // Signed one-based component, wrapping every four. The stock 32-bit
    // decrement treats zero as -4 and the minimum integer as +4.
    Index := (Abs(Target) - 1) and 3;
    if (Target <= 0) and (Target <> Low(Integer)) then Term := -Term;
    Q[Index] := Q[Index] + Term;
  end;

begin
  Q[0] := Sqr(x) - Sqr(y);
  Q[1] := 2 * (x * y);
  Q[2] := 2 * (x * z);
  Q[3] := 2 * (x * w);
  AddTerm(12, y * z);
  AddTerm(16, y * z);
  AddTerm(20, Sqr(z));
  AddTerm(24, y * w);
  AddTerm(28, y * w);
  AddTerm(32, z * w);
  AddTerm(36, z * w);
  AddTerm(40, Sqr(w));
  x := Q[0] + It^.J1;
  y := Q[1] + It^.J2;
  z := Q[2] + It^.J3;
  w := Q[3] + ExtIteration(It)^.J4;
end;

procedure NativeTgladTetra(var x, y, z, w: Double; It: TPIteration3D);
const
  H: Double = 2.8284271247461901;
  K: Double = 0.3535533905932738;
  HPlusK: Double = 3.1819805153394639;
  Limit: Double = 1e10;
var
  I, J, Power, MapPower: Integer;
  R, R2, Mag, HalfTan, Inv, ZNorm, S, T, A, B, C, NewX: Double;
  SinOmega, CosOmega, SinAngle: Double;

  function Escaped(Value: Double): Boolean;
  begin
    Result := Value >= Limit;
    if Result then
    begin
      // The stock escape sentinel bypasses the Julia addition.
      x := Limit;
      y := Limit;
      z := Limit;
    end;
  end;

begin
  Power := Max(1, OptionI(It^.PVar, 12) and 7);
  MapPower := Max(1, OptionI(It^.PVar, 16) and 7);
  for I := 1 to Power do
  begin
    // Stereographic projection using the stock half-angle expressions.
    R2 := Sqr(x) + Sqr(y);
    R := R2 + Sqr(z);
    if Escaped(R) then Exit;
    R := Sqrt(R);
    ZNorm := z / R;
    HalfTan := (Sqrt(R2) - y) / x;
    Inv := 1 / (1 + Sqr(HalfTan)) * Sqrt((1 - ZNorm) / (1 + ZNorm));
    x := (Inv + Inv) * HalfTan;
    y := (1 - Sqr(HalfTan)) * Inv;
    for J := 1 to MapPower do
    begin
      S := x * Sqr(x) - 3 * Sqr(y) * x;
      if Escaped(S) then Exit;
      T := y * Sqr(y) - 3 * Sqr(x) * y;
      B := HPlusK * T;
      T := Sqr(T);
      A := (S + K) * (H - S) - T;
      C := -K / (Sqr(S + K) + T);
      NewX := (A * x - B * y) * C;
      y := (A * y + B * x) * C;
      x := NewX;
      R := Sqr(R);
    end;
    R2 := Sqr(x) + Sqr(y);
    Mag := Sqrt(R2);
    HalfTan := (Mag - y) / x;
    Inv := 1 / (1 + Sqr(HalfTan));
    CosOmega := (1 - Sqr(HalfTan)) * Inv;
    SinOmega := (HalfTan + HalfTan) * Inv;
    Inv := 2 / (1 + R2);
    SinAngle := Inv * Mag;
    x := R * SinOmega * SinAngle;
    y := R * CosOmega * SinAngle;
    z := (Inv - 1) * R;
  end;
  x := x + It^.J1;
  y := y + It^.J2;
  z := z + It^.J3;
end;

procedure NativeKochSurf(var x, y, z, w: Double; It: TPIteration3D);
const
  FullTurn: Double = 6.283185307;
  Degrees: Double = 0.017453293;
var
  P: Pointer;
  Sector: Int64;
  Variation: Integer;
  Order, Shift, ShiftX, ShiftY, Off1, Off2, SN, CS, FoldY, Scale: Double;

  procedure FoldXZ(Offset: Double);
  begin
    x := x + Offset;
    if z >= x then ExchangeStockAxes(x, z);
    x := x - Offset;
  end;

begin
  P := It^.PVar;
  Order := OptionD(P, 16);
  Shift := OptionD(P, 24) * Degrees;
  ShiftX := OptionD(P, 32);
  ShiftY := OptionD(P, 40);
  Off1 := OptionD(P, 48);
  Off2 := OptionD(P, 56);
  Variation := OptionI(P, 128);
  x := x + ShiftX;
  y := y + ShiftY;
  Sector := Round((ArcTan2(y, x) + Shift) / FullTurn * Order);
  if (Sector < Low(Integer)) or (Sector > High(Integer)) then Sector := Low(Integer);
  SinCosD(-Sector / Order * FullTurn + Shift, SN, CS);
  FoldY := x * SN + y * CS;
  x := y * SN - x * CS - ShiftX;
  if (Variation and 2) <> 0 then FoldY := Abs(FoldY)
  else if not Odd(Sector) then FoldY := -FoldY;
  y := Off1 - Abs(FoldY - ShiftY - Off1);
  FoldXZ(Off2);
  if (Variation and 1) <> 0 then FoldXZ(Off2) else FoldXZ(-Off2);

  Scale := OptionD(P, 64);
  x := x + OptionD(P, 88);
  y := y + OptionD(P, 80);
  z := z + OptionD(P, 72);
  RotateStock(x, y, z, P, 92);
  w := w * Scale;
  x := x * Scale - OptionD(P, 88);
  y := y * Scale - OptionD(P, 80);
  z := z * Scale - OptionD(P, 72);
end;
