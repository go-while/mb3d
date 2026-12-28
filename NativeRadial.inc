{$push}
{$asmmode intel}
// Keep the squares in the x87 exponent range. Each input can survive
// eight _sqr_3D calls even when its square no longer fits in Double.
function StockRadius(X, Y, Z: Double): Double;
var
  Value: Double;
  SavedCW, TargetCW: Word;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    fld X; fmul st(0),st(0)
    fld Y; fmul st(0),st(0)
    fld Z; fmul st(0),st(0)
    faddp; faddp; fsqrt; fstp Value
    fnclex; fldcw SavedCW
  end;
  Result := Value;
end;

// Even a radius outside Double can have a representable fractional
// power. The original code passes the live FSQRT result to FYL2X.
function StockRadiusPower(X, Y, Z, Exponent: Double): Double;
var
  Value: Double;
  SavedCW, TargetCW: Word;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    fld Exponent
    fld X; fmul st(0),st(0)
    fld Y; fmul st(0),st(0)
    fld Z; fmul st(0),st(0)
    faddp; faddp; fsqrt; fyl2x
    fld1; fld st(1); fprem; f2xm1; faddp; fscale
    fstp Value; fstp st(0)
    fnclex; fldcw SavedCW
  end;
  Result := Value;
end;

// FPATAN keeps its extra precision until the exponent multiplication.
// Rounding the angle first changes high powers near a quadrant boundary.
function ScaledStockAngle(Y, X, Exponent: Double): Double;
var
  Value: Double;
  SavedCW, TargetCW: Word;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    fld Y; fld X; fpatan; fmul Exponent; fstp Value
    fnclex; fldcw SavedCW
  end;
  Result := Value;
end;
{$pop}

// The IQ variants keep either X or Y as their polar axis. NoYZ drops
// the last two Julia additions, but retains the same azimuth.
type TIQAxis = (iqBulb, iqNormal, iqPine);

procedure IQSpatial(var X, Y, Z: Double; It: TPIteration3D; Axis: TIQAxis;
  NoYZ: Boolean);
var
  P: Pointer;
  A, B, Radius, S, C, U, V, ZMul: Double;
begin
  P := It^.PVar;
  A := OptionD(P, 16);
  B := OptionD(P, 24);
  ZMul := OptionD(P, 32);
  Radius := StockRadiusPower(X, Y, Z, A);
  if Axis = iqBulb then
  begin
    SinCosD(ScaledStockAngle(StockRadius(X, Z, 0), Y, A), S, C);
    SinCosD(ScaledStockAngle(X, Z, B), U, V);
    X := S * U * Radius;
    Y := C * Radius;
    Z := S * V * ZMul * Radius;
  end
  else
  begin
    SinCosD(ScaledStockAngle(StockRadius(Y, Z, 0), X, A), S, C);
    SinCosD(ScaledStockAngle(Y, Z, B), U, V);
    if Axis = iqNormal then
    begin
      X := S * Radius;
      Y := C * U * Radius;
      Z := C * V * ZMul * Radius;
    end
    else
    begin
      X := C * Radius;
      Y := S * V * Radius;
      Z := S * U * ZMul * Radius;
    end;
  end;
  X := X + It^.J1;
  if not NoYZ then
  begin
    Y := Y + It^.J2;
    Z := Z + It^.J3;
  end;
end;

procedure NativeIQbulb(var x, y, z, w: Double; It: TPIteration3D);
begin
  IQSpatial(x, y, z, It, iqBulb, False);
end;

procedure NativeIQNormBulb(var x, y, z, w: Double; It: TPIteration3D);
begin
  IQSpatial(x, y, z, It, iqNormal, False);
end;

procedure NativeIQNormBulbNoYZ(var x, y, z, w: Double; It: TPIteration3D);
begin
  IQSpatial(x, y, z, It, iqNormal, True);
end;

procedure NativeIQPineTree(var x, y, z, w: Double; It: TPIteration3D);
begin
  IQSpatial(x, y, z, It, iqPine, False);
end;

procedure NativeIQPineTreeNoYZ(var x, y, z, w: Double; It: TPIteration3D);
begin
  IQSpatial(x, y, z, It, iqPine, True);
end;

procedure NativeIQbulbold(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  R, Rxy, Rz, Theta, Phi, S, C, U, V, B: Double;
begin
  P := It^.PVar;
  B := OptionD(P, 24);
  R := StockRadius(x, y, z);
  Rxy := StockRadiusPower(x, y, z, OptionD(P, 16));
  if OptionI(P, 36) = 0 then Rz := Rxy else Rz := StockLogPower(R, B);
  Theta := StockAngle(StockRadius(x, z, 0), R + y);
  Phi := StockAngle(z, x);
  if (OptionI(P, 40) = 0) and (x < 0) then
    if z < 0 then Phi := Phi + Pi else Phi := Phi - Pi;
  SinCosD((Theta + Theta) * B, S, C);
  SinCosD(Phi * B, U, V);
  x := Rxy * S * U + It^.J1;
  y := Rxy * C + It^.J2;
  z := Rz * V * S * OptionD(P, 32) + It^.J3;
end;

procedure NativeMandelView(var x, y, z, w: Double; It: TPIteration3D);
var
  A, B, R, S1, C1, S2, C2, S3, C3: Double;
begin
  A := OptionD(It^.PVar, 16);
  B := OptionD(It^.PVar, 24);
  SinCosD(ScaledStockAngle(y,x, A), S1, C1);
  SinCosD(ScaledStockAngle(z,y, A), S2, C2);
  SinCosD(ScaledStockAngle(z,x, A), S3, C3);
  R := StockRadiusPower(x, y, z, A);
  x := (C1*C3 - S2*S3*S1) * R + It^.J1;
  y := S1*C2*R + It^.J2;
  z := (S2*C3*S1 + C1*S3) * R * B + It^.J3;
end;

type TMagMode = (magPlain, magAbs, magAbs2, magAbs3, magSwitch);

{$push}
{$asmmode intel}
procedure MagSpatial(var X, Y, Z: Double; It: TPIteration3D; Mode: TMagMode);
const
  FoldMode = Ord(magAbs);
  SubtractMode = Ord(magAbs2);
  FlipMode = Ord(magAbs3);
  SwitchMode = Ord(magSwitch);
var
  P: Pointer;
  Kind: Integer;
  Power, Axiom1, Axiom2, RadialOffset, Second, Shift, AngleScale, R2: Double;
  Coord, Julia, Factor, Magnitude, Angle: array[0..2] of Double;
  SavedCW, TargetCW: Word;
begin
  P := It^.PVar;
  Power := OptionD(P, 16);
  Axiom1 := OptionD(P, 24);
  Axiom2 := OptionD(P, 32);
  Shift := OptionD(P, 40);
  if Mode in [magAbs, magAbs2] then AngleScale := Axiom1
  else AngleScale := Power;
  Kind := Ord(Mode);
  Coord[0] := X; Coord[1] := Y; Coord[2] := Z;
  Julia[0] := It^.J1; Julia[1] := It^.J2; Julia[2] := It^.J3;
  // Stock uses CosShift as the X multiplier and stops at option 56.
  Factor[0] := Shift;
  Factor[1] := OptionD(P, 48);
  Factor[2] := OptionD(P, 56);
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    lea rcx,Coord; lea r8,Magnitude; lea r9,Angle
    lea r10,Julia; lea r11,Factor
    fld Axiom2; fstp RadialOffset
    fld Power; fmul Axiom1; fstp Second

    // Only the axis roots use the Double spill. Keep sqrt(X^2+(Y^2+Z^2))
    // on the stack, with the original exponent range, for all three angles.
    fld qword ptr [rcx]; fmul st(0),st(0)
    fld qword ptr [rcx+8]; fmul st(0),st(0)
    fld qword ptr [rcx+16]; fmul st(0),st(0)
    faddp st(1),st(0); faddp st(1),st(0); fst R2; fsqrt
    xor edx,edx
  @Roots:
    fld qword ptr [rcx+rdx]; fmul st(0),st(0)
    fmul RadialOffset; fadd R2; fsqrt; fstp qword ptr [r8+rdx]
    add edx,8; cmp edx,24; jb @Roots

    // One FPREM, as in stock. Reload each rounded root and spill its power.
    xor edx,edx
  @Powers:
    fld Power; fld qword ptr [r8+rdx]; fabs; fyl2x
    fld1; fld st(1); fprem; f2xm1; faddp st(1),st(0); fscale
    fxch st(1); fstp st(0); fstp qword ptr [r8+rdx]
    add edx,8; cmp edx,24; jb @Powers

    xor edx,edx
  @Angles:
    fld qword ptr [rcx+rdx]; fabs; fmul Second
    fld st(1); fxch st(1); fpatan; fstp qword ptr [r9+rdx]
    add edx,8; cmp edx,24; jb @Angles

    // MSW changes the stored power before multiplication. The stock
    // comparison is zero versus operand. Both signed zeros take the flip.
    cmp Kind,SwitchMode; jne @Project
    xor edx,edx
  @Switch:
    fld qword ptr [r10+rdx]; fldz; fcompp
    fnstsw ax; test ah,$41; jz @NextSwitch
    fld qword ptr [rcx+rdx]; fldz; fcompp
    fnstsw ax; test ah,$41; jz @NextSwitch
    fld qword ptr [r8+rdx]; fchs; fstp qword ptr [r8+rdx]
  @NextSwitch:
    add edx,8; cmp edx,24; jb @Switch

  @Project:
    xor edx,edx
  @Axis:
    fld qword ptr [r9+rdx]; fmul AngleScale; fadd Shift; fcos
    fmul qword ptr [r8+rdx]
    cmp Kind,FlipMode; jne @JuliaTerm
    fld qword ptr [rcx+rdx]; fldz; fcompp
    fnstsw ax; test ah,$41; jz @JuliaTerm
    fchs
  @JuliaTerm:
    fld qword ptr [r10+rdx]; fmul qword ptr [r11+rdx]
    cmp Kind,SubtractMode; jne @AddTerm
    fldz; fcomp st(1); fnstsw ax; test ah,$41; jz @AddTerm
    fsubp st(1),st(0); jmp @Store
  @AddTerm:
    faddp st(1),st(0)
    cmp Kind,FoldMode; jne @Store
    fabs
  @Store:
    fstp qword ptr [rcx+rdx]
    add edx,8; cmp edx,24; jb @Axis
    fstp st(0)
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r8','r9','r10','r11'];
  X := Coord[0]; Y := Coord[1]; Z := Coord[2];
end;
{$pop}

procedure NativeMagVsXYZ(var x, y, z, w: Double; It: TPIteration3D);
begin
  MagSpatial(x, y, z, It, magPlain);
end;

procedure NativeMagVsXYZabs(var x, y, z, w: Double; It: TPIteration3D);
begin
  MagSpatial(x, y, z, It, magAbs);
end;

procedure NativeMagVsXYZabs2(var x, y, z, w: Double; It: TPIteration3D);
begin
  MagSpatial(x, y, z, It, magAbs2);
end;

procedure NativeMagVsXYZabs3(var x, y, z, w: Double; It: TPIteration3D);
begin
  MagSpatial(x, y, z, It, magAbs3);
end;

procedure NativeMagVsXYZmsw(var x, y, z, w: Double; It: TPIteration3D);
begin
  MagSpatial(x, y, z, It, magSwitch);
end;

procedure NativeManowarBulb(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  A, M, H, R, S, C, U, V, PrevX, PrevY, PrevZ: Double;
begin
  // The Win32 formula keeps the preceding point in XMM0/XMM1 across
  // calls. Win64 uses the same orbit scratch as KaliLinCombSSE2sm.
  if It^.bFirstIt = 0 then
  begin
    Inc(It^.bFirstIt);
    It^.Dfree1 := 0;
    It^.Dfree2 := 0;
    It^.Deriv2 := 0;
    Exit;
  end;
  P := It^.PVar;
  A := OptionD(P, 16);
  M := OptionD(P, 32);
  H := OptionD(P, 40);
  R := StockRadiusPower(x, y, z, A);
  SinCosD(ScaledStockAngle(y,x, A), S, C);
  SinCosD(ScaledStockAngle(z, StockRadius(y, x, 0), A), U, V);
  PrevX := It^.Dfree1 * M;
  PrevY := It^.Dfree2 * M;
  PrevZ := It^.Deriv2 * M;
  RotateStock(PrevX, PrevY, PrevZ, P, 44);
  It^.Dfree1 := x;
  It^.Dfree2 := y;
  // The stock code reloads the upper lane of the z,w pair.
  It^.Deriv2 := w;
  x := C * V * R + (x * H + (PrevX + It^.J1));
  y := S * V * R + (y * H + (PrevY + It^.J2));
  z := U * R * OptionD(P, 24) + (z * H + (PrevZ + It^.J3));
end;

procedure NativeDECombISphPlane(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  S: Double;
begin
  P := It^.PVar;
  if It^.bFirstIt = 0 then
  begin
    Inc(It^.bFirstIt);
    x := x - OptionD(P, 48);
    y := y - OptionD(P, 56);
    z := z - OptionD(P, 64);
    S := OptionD(P, 40) / (Sqr(x) + Sqr(y) + Sqr(z));
    x := x * S - OptionD(P, 16);
    y := y * S - OptionD(P, 24);
    z := z * S - OptionD(P, 32);
  end
  else
  begin
    S := Sqrt(It^.Rout);
    x := x * S;
    y := y * S;
    z := z * S;
  end;
end;

// The two quaternion folds sort the input axes differently, then use
// the same three products. Keep both cross terms until X is replaced.
procedure SymmetryQuaternion(var x, y, z: Double; It: TPIteration3D); inline;
var
  XY, XZ: Extended;
begin
  XY := Extended(x) * y;
  XZ := Extended(x) * z;
  x := Sqr(Extended(x)) - Sqr(Extended(y)) - Sqr(Extended(z)) + It^.J1;
  y := XY + XY + It^.J2;
  z := XZ + XZ + It^.J3;
end;

procedure NativeMsltoeFoldQuat(var x, y, z, w: Double; It: TPIteration3D);
begin
  // The comparison mask swaps ties as well as unordered pairs.
  if not (Sqr(Extended(x)) > Sqr(Extended(z))) then ExchangeStockAxes(x, z);
  if not (Sqr(Extended(x)) > Sqr(Extended(y))) then ExchangeStockAxes(x, y);
  if not (Sqr(Extended(y)) > Sqr(Extended(z))) then ExchangeStockAxes(y, z);
  SymmetryQuaternion(x, y, z, It);
end;

procedure NativeMsltoeSym3(var x, y, z, w: Double; It: TPIteration3D);
var
  XX, YY, Factor, XY, Height: Extended;
begin
  if not (Abs(y) > Abs(z)) then ExchangeStockAxes(y, z);
  if y >= z then
  begin
    x := -x;
    z := -z;
  end;
  Factor := 1 - Sqr(Extended(z)) / It^.Rout;
  XX := Sqr(Extended(x));
  YY := Sqr(Extended(y));
  XY := (Factor * x) * y;
  Height := z * Sqrt(YY + XX);
  x := (XX - YY) * Factor + It^.J1;
  z := Height + Height + It^.J3;
  y := (XY + XY) * OptionD(It^.PVar, 16) + It^.J2;
end;

procedure NativeMsltoeSym4(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
begin
  P := It^.PVar;
  if not (Abs(x) > Abs(Extended(z)) * OptionS(P, 12)) then ExchangeStockAxes(x, z);
  if not (Abs(x) > Abs(Extended(y)) * OptionS(P, 16)) then ExchangeStockAxes(x, y);
  // The last FLD ST(2) reads z a second time after the duplicate.
  if not (Abs(z) > Abs(Extended(z)) * OptionS(P, 20)) then ExchangeStockAxes(y, z);
  // FTST followed by JC skips the negation on negative products.
  if Extended(z) * x >= 0 then z := -z;
  if Extended(y) * x >= 0 then y := -y;
  SymmetryQuaternion(x, y, z, It);
end;

procedure NativeMsltoeSym(var x, y, z, w: Double; It: TPIteration3D);
var
  K: PDouble;
  Angle, Rotation, SN, CS, U, V, Factor, NewX, NewY, NewZ: Double;
  XX, UU, VV: Extended;
begin
  K := PDouble(It^.PVar);
  Angle := StockAngle(z, y) + K[4];
  Rotation := 0;
  // The original stores both angles as Doubles after each sector step.
  while Angle > K[0] do
  begin
    Angle := Angle - K[1];
    Rotation := Rotation - K[1];
  end;
  ShapeFoldSinCos(Rotation, SN, CS);
  U := Extended(y) * CS - Extended(z) * SN;
  V := Extended(y) * SN + Extended(z) * CS;
  XX := Sqr(Extended(x));
  UU := Sqr(Extended(U));
  VV := Sqr(Extended(V));
  Factor := K[2] - VV / (XX + UU + VV);
  NewX := (XX - UU) * Factor;
  NewY := Extended(K[3]) * x * U * Factor;
  NewZ := Sqrt(XX + UU) * (Extended(K[3]) * V);
  x := NewX + It^.J1;
  y := Extended(NewY) * CS + Extended(NewZ) * SN + It^.J2;
  z := Extended(NewZ) * CS - Extended(NewY) * SN + It^.J3;
end;

procedure NativeMakin3D34(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  XX, YY, ZZ, Limiter, NewY, NewZ: Extended;

  function FuzzyAxis(V, V2, Other, Other2: Extended; Mode: Integer): Extended;
  var
    Product: Extended;
  begin
    Product := x * V;
    if (Mode > 0) or ((Mode < 0) and (Other <= 0)) then Other2 := -Other2;
    Result := (Product + Product) * (1 + Other2 / (XX + V2 + Limiter));
  end;

begin
  P := It^.PVar;
  XX := Sqr(Extended(x));
  YY := Sqr(Extended(y));
  ZZ := Sqr(Extended(z));
  Limiter := Abs(OptionD(P, 24));
  NewY := FuzzyAxis(y, YY, z, ZZ, OptionI(P, 12));
  NewZ := FuzzyAxis(z, ZZ, y, YY, OptionI(P, 16));
  z := NewZ + It^.J3;
  y := NewY + It^.J2;
  x := XX - YY - ZZ + It^.J1;
end;

// Both stock power sequences split the logarithmic product into an
// integer and a fraction. An infinite product has an undefined fraction.
procedure NativeMakinNSRtri(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  N, SinXY, CosXY, SinYZ, CosYZ, SinZX, CosZX, Radius: Double;
  Scale: Extended;
begin
  P := It^.PVar;
  N := OptionD(P, 16);
  ShapeFoldSinCos(Extended(StockAngle(y, x)) * N, SinXY, CosXY);
  ShapeFoldSinCos(Extended(StockAngle(z, y)) * N, SinYZ, CosYZ);
  ShapeFoldSinCos(Extended(StockAngle(x, z)) * N, SinZX, CosZX);
  Radius := StockRadiusPower(x, y, z, N);
  z := SinYZ * CosZX;
  x := CosXY * SinZX;
  y := SinXY * CosYZ;
  Scale := Radius / StockRadius(x, y, z);
  x := x * Scale + It^.J1;
  y := y * Scale + It^.J2;
  z := z * Scale * OptionD(P, 24) + It^.J3;
end;

{$push}
{$asmmode intel}
// Keep It in R11 so FNSTSW AX cannot damage its address. FSINCOS
// sets C2 and leaves just the argument for |angle| >= 2^63. Replace
// it with two quiet NaNs on that path to keep the same stack depth.
procedure NativeAexTorusPow(var x, y, z, w: Double; It: TPIteration3D);
var
  Theta, SinTheta, CosTheta, SinCentre, CosCentre, Across, Height, SavedR: Double;
  SavedCW, TargetCW: Word;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov r11,It; mov r10,[r11+TIteration3D.PVar]
    mov rcx,x; mov rdx,y; mov r8,z

    // Scale the live FPATAN result. Only the donut centre uses Theta.
    fld qword ptr [rdx]; fld qword ptr [rcx]; fpatan; fst Theta
    fmul qword ptr [r10-16]
    fsincos; fnstsw ax; test ah,$04; jz @Scaled
    fldz; fdiv st(0),st(0); fst st(1)
  @Scaled:
    fstp CosTheta; fstp SinTheta
    fld Theta; fsincos; fnstsw ax; test ah,$04; jz @Centre
    fldz; fdiv st(0),st(0); fst st(1)
  @Centre:
    fstp CosCentre; fstp SinCentre

    fld qword ptr [rcx]; fmul st(0),st(0)
    fld qword ptr [rdx]; fmul st(0),st(0); faddp st(1),st(0); fsqrt
    fld qword ptr [r8]; fpatan; fmul qword ptr [r10-16]
    fsincos; fnstsw ax; test ah,$04; jz @Polar
    fldz; fdiv st(0),st(0); fst st(1)
  @Polar:
    fadd qword ptr [r10-40]
    cmp dword ptr [r10-44],0; je @Axes
    fxch st(1)
  @Axes:
    fstp Across; fstp Height

    // Squared distance to the centre line of the torus.
    fld qword ptr [rcx]; fld CosCentre; fmul qword ptr [r10-24]; fchs
    faddp st(1),st(0); fmul st(0),st(0)
    fld qword ptr [rdx]; fld SinCentre; fmul qword ptr [r10-24]; fchs
    faddp st(1),st(0); fmul st(0),st(0); faddp st(1),st(0)
    fld qword ptr [r8]; fmul st(0),st(0); faddp st(1),st(0)
    fld qword ptr [r10-16]; fmul qword ptr [r10]
    fxch st(1); fabs; fyl2x
    fld1; fld st(1); fprem; f2xm1; faddp st(1),st(0); fscale; fstp st(1)

    // X uses the live power. Y and Z reload its Double spill.
    fst SavedR; fmul Across; fmul CosTheta; fadd qword ptr [r11+TIteration3D.J1]
    fld SavedR; fmul Across; fmul SinTheta; fadd qword ptr [r11+TIteration3D.J2]
    fld SavedR; fmul Height; fadd qword ptr [r11+TIteration3D.J3]
    fmul qword ptr [r10-32]
    fstp qword ptr [r8]; fstp qword ptr [rdx]; fstp qword ptr [rcx]
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r8','r10','r11'];
end;
{$pop}

procedure NativeAexOcto(var x, y, z, w: Double; It: TPIteration3D);
var
  NewX, NewY: Extended;
begin
  NewX := Extended(x) * z * OptionD(It^.PVar, 16) + It^.J1;
  NewY := (Sqr(Extended(z)) - Sqr(Extended(x))) * OptionD(It^.PVar, 24) + It^.J2;
  z := y + It^.J3;
  y := NewY;
  x := NewX;
end;

{$push}
{$asmmode intel}
procedure NativeRuckerbulb(var x, y, z, w: Double; It: TPIteration3D);
var
  Radius, ZRadius, SinZ, CosZ, SinXY, CosXY: Double;
  SavedCW, TargetCW: Word;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov r11,It; mov r10,[r11+TIteration3D.PVar]
    mov rcx,x; mov rdx,y; mov r8,z

    // The optional second power starts with the stored radius.
    fld qword ptr [rcx]; fmul st(0),st(0)
    fld qword ptr [rdx]; fmul st(0),st(0)
    fld qword ptr [r8]; fmul st(0),st(0)
    faddp st(1),st(0); faddp st(1),st(0); fsqrt; fst ZRadius
    fld qword ptr [r10-16]; fxch st(1); fabs; fyl2x
    fld1; fld st(1); fprem; f2xm1; faddp st(1),st(0); fscale; fstp st(1)
    fstp Radius
    cmp dword ptr [r10-36],0; jne @Separate
    fld Radius; jmp @StoreZ
  @Separate:
    fld ZRadius; fld qword ptr [r10-24]; fxch st(1); fabs; fyl2x
    fld1; fld st(1); fprem; f2xm1; faddp st(1),st(0); fscale; fstp st(1)
  @StoreZ:
    fstp ZRadius

    // Correct atan2(-x,z) only for x < 0 in atan mode. The original
    // signed JL after AND AH,$41 can never select addition of pi.
    fld qword ptr [rcx]; fchs; fld qword ptr [r8]; fpatan
    cmp dword ptr [r10-40],0; jne @ScaleZ
    fld qword ptr [rcx]; fldz; fcompp; fnstsw ax; test ah,$41; jnz @ScaleZ
    fldpi; fmul qword ptr [r10]; fsubp st(1),st(0)
  @ScaleZ:
    fmul qword ptr [r10-24]
    fsincos; fnstsw ax; test ah,$04; jz @Vertical
    fldz; fdiv st(0),st(0); fst st(1)
  @Vertical:
    fstp CosZ; fstp SinZ
    fld qword ptr [rdx]; fld qword ptr [rcx]; fpatan; fmul qword ptr [r10-16]
    fsincos; fnstsw ax; test ah,$04; jz @Horizontal
    fldz; fdiv st(0),st(0); fst st(1)
  @Horizontal:
    fstp CosXY; fstp SinXY

    fld Radius; fmul CosZ; fmul CosXY; fchs; fadd qword ptr [r11+TIteration3D.J1]
    fld Radius; fmul CosZ; fmul SinXY; fchs; fadd qword ptr [r11+TIteration3D.J2]
    fld ZRadius; fmul SinZ; fmul qword ptr [r10-32]; fadd qword ptr [r11+TIteration3D.J3]
    fstp qword ptr [r8]; fstp qword ptr [rdx]; fstp qword ptr [rcx]
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r8','r10','r11'];
end;
{$pop}

procedure NativeQuad3Db(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Modes: Integer;
  XX, YY, XY, R2, Factor: Extended;

  function VariantAxis(V, J: Extended; Mode: Integer): Extended;
  begin
    case Mode and 3 of
      0: Result := Abs(V) + J;
      1: Result := Abs(V + J);
      2: Result := (Abs(V + J) - Abs(V - J)) - V;
    else
      Result := V + J;
    end;
  end;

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
    x := It^.J1;
    y := It^.J2;
    z := It^.J3;
  end
  else
  begin
    Modes := OptionI(P, 52);
    Factor := OptionD(P, 48) - Sqr(Extended(z)) / R2;
    XY := Extended(x) * y;
    x := VariantAxis((XX - YY) * OptionD(P, 16) * Factor, It^.J1, Modes);
    y := VariantAxis(XY * OptionD(P, 24) * Factor, It^.J2, Modes shr 2);
    z := VariantAxis(z * Sqrt(R2) * OptionD(P, 32), It^.J3, Modes shr 4);
  end;
end;

procedure NativeQuintic(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  K: PDouble;
  A, B, C, D, Direction, XYZ, NewX, NewY: Double;

  function Axis(U, V, T, J: Extended): Double;
  var
    U2, U3, V2, T2, VT: Double;
    Sum, Fourth: Extended;
  begin
    U2 := Sqr(U);
    U3 := Sqr(U) * U;
    V2 := Sqr(V);
    T2 := Sqr(T);
    VT := V * T;
    Sum := Extended(U3) * U2;
    Sum := Sum + (Extended(V2) + T2 + Extended(VT) * A) * U3 * K[0];
    Fourth := Sqr(Extended(V2)) + Sqr(Extended(T2));
    Fourth := Fourth + Extended(VT) * V2 * B;
    Fourth := Fourth + Sqr(Extended(VT)) * C;
    Fourth := Fourth + Extended(VT) * T2 * B;
    Sum := Sum + Fourth * U * K[1];
    Sum := Sum + (V + T) * XYZ * U * D;
    Result := Sum * Direction + J;
  end;

begin
  P := It^.PVar;
  K := PDouble(P);
  A := OptionD(P, 16);
  B := OptionD(P, 24);
  C := OptionD(P, 32);
  D := OptionD(P, 40);
  if OptionI(P, 44) <> 0 then Direction := -1 else Direction := 1;
  XYZ := Extended(x) * y * z;
  NewX := Axis(x, y, z, It^.J1);
  NewY := Axis(y, z, x, It^.J2);
  z := Axis(z, x, y, It^.J3);
  y := NewY;
  x := NewX;
end;

// Each Beth polynomial cycles the axes after saving the squares and
// fourth powers to Double temporaries.
type
  TBethAxis = record
    V, V2, V4: Double;
  end;

function BethPowers(V: Double): TBethAxis; inline;
begin
  Result.V := V;
  Result.V2 := Sqr(V);
  Result.V4 := Sqr(Result.V2);
end;

procedure NativeBeth1522(var x, y, z, w: Double; It: TPIteration3D);
var
  K: PDouble;
  Xp, Yp, Zp: TBethAxis;

  function Axis(const A, B, C: TBethAxis; J: Extended): Extended;
  var
    Sum, Cross: Extended;
  begin
    Sum := Extended(K[1]) * B.V4 + Extended(K[2]) * C.V4;
    Cross := Extended(K[4]) * B.V2 * C.V2
      - (Extended(K[2]) * B.V2 + Extended(K[1]) * C.V2) * A.V2;
    Result := J - (Extended(K[0]) * A.V) * (Sum - (Cross + A.V4) * K[3]);
  end;

begin
  K := PDouble(It^.PVar);
  Xp := BethPowers(x);
  Yp := BethPowers(y);
  Zp := BethPowers(z);
  x := Axis(Xp, Yp, Zp, It^.J1);
  y := Axis(Yp, Zp, Xp, It^.J2);
  z := Axis(Zp, Xp, Yp, It^.J3);
end;

procedure NativeBeth651(var x, y, z, w: Double; It: TPIteration3D);
var
  K: PDouble;
  Xp, Yp, Zp: TBethAxis;

  function Axis(const A, B, C: TBethAxis; J: Extended): Extended;
  var
    Sum, Cross: Extended;
  begin
    Sum := Extended(K[1]) * B.V4 + Extended(K[5]) * C.V4;
    Cross := Extended(K[6]) * B.V2 * C.V2
      - (Extended(K[7]) * B.V2 + Extended(K[0]) * C.V2) * A.V2;
    Cross := Cross + Extended(K[3]) * A.V4;
    Result := (Extended(K[4]) * B.V * C.V) * (Sum - Cross * K[2]) + J;
  end;

begin
  K := PDouble(It^.PVar);
  Xp := BethPowers(x);
  Yp := BethPowers(y);
  Zp := BethPowers(z);
  x := Axis(Xp, Yp, Zp, It^.J1);
  y := Axis(Yp, Zp, Xp, It^.J2);
  z := Axis(Zp, Xp, Yp, It^.J3);
end;

procedure NativeBeth1032(var x, y, z, w: Double; It: TPIteration3D);
var
  K: PDouble;
  Xp, Yp, Zp: TBethAxis;

  function Axis(const A, B, C: TBethAxis; J: Extended): Extended;
  var
    Sum, Cross: Extended;
  begin
    Sum := Extended(K[1]) * B.V4 * B.V2 + Extended(K[2]) * C.V4 * C.V2;
    Sum := Sum - Extended(K[3]) * B.V4 * C.V2;
    Sum := Sum - Extended(K[4]) * B.V2 * C.V4;
    Cross := Extended(K[7]) * B.V4 + Extended(K[8]) * C.V4
      - Extended(K[12]) * B.V2 * C.V2;
    Sum := Sum - (Extended(K[11]) * A.V2) * Cross;
    Cross := Extended(K[6]) * B.V2 + Extended(K[5]) * C.V2;
    Sum := Sum - (Extended(K[10]) * A.V4) * Cross;
    Sum := Sum + Extended(K[9]) * A.V4 * A.V2;
    Result := (Extended(K[0]) * A.V) * Sum + J;
  end;

begin
  K := PDouble(It^.PVar);
  Xp := BethPowers(x);
  Yp := BethPowers(y);
  Zp := BethPowers(z);
  x := Axis(Xp, Yp, Zp, It^.J1);
  y := Axis(Yp, Zp, Xp, It^.J2);
  z := Axis(Zp, Xp, Yp, It^.J3);
end;

{$push}
{$asmmode intel}
procedure NativeFuzzy(var x, y, z, w: Double; It: TPIteration3D);
var
  SavedCW, TargetCW: Word;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov r11,It; mov r10,[r11+TIteration3D.PVar]
    mov rcx,x; mov rdx,y; mov r8,z

    // Both angles use (iteration + 1) * Power. Keep Rout below them.
    fld1; fiadd dword ptr [r11+TIteration3D.ItResultI]; fmul qword ptr [r10-16]
    fld qword ptr [r11+TIteration3D.Rout]; fld st(0); fsqrt; fdivr qword ptr [r8]
    fld1; fld st(1); fmul st(0),st(0); fsubp st(1),st(0); fsqrt
    fpatan; fmul st(0),st(2)
    fld qword ptr [rdx]; fld qword ptr [rcx]; fpatan; fmulp st(3),st(0)
    fsincos; fnstsw ax; test ah,$04; jz @Latitude
    fldz; fdiv st(0),st(0); fst st(1)
  @Latitude:
    fxch st(3)
    fsincos; fnstsw ax; test ah,$04; jz @Longitude
    fldz; fdiv st(0),st(0); fst st(1)
  @Longitude:
    fxch st(3)
    // ST0..4 = Rout, sin(lon), sin(lat), cos(lon), cos(lat).
    // Form exp((Power - 1) * ln(Rout)) with the worker's two conversions.
    fld1; fsubr qword ptr [r10-16]; fxch st(1)
    fldln2; fxch st(1); fyl2x; fxch st(1); fmulp st(1),st(0)
    fldl2e; fmulp st(1),st(0)
    fld st(0); frndint; fsub st(1),st(0); fxch st(1)
    f2xm1; fld1; faddp st(1),st(0); fscale; fstp st(1)
    fmul st(2),st(0); fmulp st(4),st(0)
    fmul st(0),st(3); fmul qword ptr [r10-24]; fadd qword ptr [r11+TIteration3D.J2]
    fstp qword ptr [rdx]
    fsubr qword ptr [r11+TIteration3D.J3]; fstp qword ptr [r8]
    fmulp st(1),st(0); fadd qword ptr [r11+TIteration3D.J1]; fstp qword ptr [rcx]
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r8','r10','r11'];
end;

procedure NativeRiemann(var x, y, z, w: Double; It: TPIteration3D);
var
  SavedCW, TargetCW: Word;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov r11,It; mov r10,[r11+TIteration3D.PVar]
    mov rcx,x; mov rdx,y; mov r8,z

    // Normalize first, then project from the Y pole. ST0..2 = V, 1, U.
    fld qword ptr [rcx]; fld qword ptr [rdx]; fld qword ptr [r8]
    fld qword ptr [r11+TIteration3D.Rout]; fsqrt; fld1; fdivrp st(1),st(0)
    fmul st(3),st(0); fmul st(2),st(0); fmulp st(1),st(0)
    fld1; fsub st(2),st(0); fdivr st(2),st(0); fxch st(2)
    fmul st(3),st(0); fmulp st(1),st(0)

    // Form atan2(2*T, T*T-1) for U then V, keeping both angles live.
    fld st(2); fmul st(0),st(3); fsub st(0),st(2)
    fxch st(1); fxch st(3); fadd st(0),st(0); fxch st(1); fpatan
    fld st(2); fmul st(0),st(3); fsub st(0),st(2)
    fxch st(1); fxch st(3); fadd st(0),st(0); fxch st(1); fpatan
    fld qword ptr [r10-16]; fmul st(3),st(0); fmulp st(1),st(0)
    fsincos; fnstsw ax; test ah,$04; jz @MapV
    fldz; fdiv st(0),st(0); fst st(1)
  @MapV:
    fadd st(0),st(2); fdivp st(1),st(0); fxch st(2)
    fsincos; fnstsw ax; test ah,$04; jz @MapU
    fldz; fdiv st(0),st(0); fst st(1)
  @MapU:
    fadd st(0),st(2); fdivp st(1),st(0)

    // ST0..2 = mapped U, 1, mapped V. Undo the projection.
    fld st(0); fmul st(0),st(1); fld st(3); fmul st(0),st(4); faddp st(1),st(0)
    fld st(0); fadd st(0),st(3); fdivr st(0),st(3)
    fxch st(1); fsubrp st(3),st(0)
    fmul st(3),st(0); fmul st(2),st(0); fmulp st(1),st(0)

    // Keep the ln and log2(e) steps and the nearest-integer split.
    fld qword ptr [r10-16]; fmul qword ptr [r10-8]
    fld qword ptr [r11+TIteration3D.Rout]; fldln2; fxch st(1); fyl2x
    fxch st(1); fmulp st(1),st(0); fldl2e; fmulp st(1),st(0)
    fld st(0); frndint; fsub st(1),st(0); fxch st(1)
    f2xm1; fld1; faddp st(1),st(0); fscale; fstp st(1)
    fmul st(3),st(0); fmul st(2),st(0); fmulp st(1),st(0)
    fadd st(0),st(0); fadd qword ptr [r11+TIteration3D.J1]; fstp qword ptr [rcx]
    fadd qword ptr [r11+TIteration3D.J2]; fstp qword ptr [rdx]
    fadd st(0),st(0); fadd qword ptr [r11+TIteration3D.J3]; fstp qword ptr [r8]
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r8','r10','r11'];
end;
{$pop}
