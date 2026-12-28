procedure SurfVaryScale(It: TPIteration3D; Distance: PtrUInt); inline;
begin
  if It^.bFirstIt <= 0 then
  begin
    Inc(It^.bFirstIt);
    It^.VaryScale := OptionD(It^.PVar, 16);
  end;
  It^.VaryScale := It^.VaryScale + (Abs(It^.VaryScale) - 1) * OptionD(It^.PVar, Distance);
end;

function SurfMultiplier(P: Pointer; R, Scale: Double): Double; inline;
begin
  { Boxscale packs the original scale divided by MinR^2, even for varying scales. }
  if not (R >= OptionD(P, 32)) then Result := OptionD(P, 24)
  else if R <= 1 then Result := Scale / R
  else Result := Scale;
end;

procedure SurfApply(var X, Y, Z, W: Double; M: Double; It: TPIteration3D); inline;
begin
  W := W * M;
  Z := Z * M + It^.J3;
  Y := Y * M + It^.J2;
  X := X * M + It^.J1;
end;

procedure NativeAmazingSurf(var X, Y, Z, W: Double; It: TPIteration3D);
var
  P: Pointer;
  Fold, R: Double;
begin
  P := It^.PVar;
  SurfVaryScale(It, 84);
  Fold := OptionD(P, 40);
  X := Abs(X + Fold) - (Abs(X - Fold) + X);
  Y := Abs(Y + Fold) - (Abs(Y - Fold) + Y);
  R := Sqr(X) + Sqr(Y);
  if OptionI(P, 88) = 0 then R := R + Sqr(Z);
  SurfApply(X, Y, Z, W, SurfMultiplier(P, R, It^.VaryScale), It);
  RotateStock(X, Y, Z, P, 44);
end;

procedure NativeAmazingSurf2(var X, Y, Z, W: Double; It: TPIteration3D);
var
  P: Pointer;
  Flags: Integer;
  Fold, R: Double;

  function FoldAxis(V: Double; Mask: Integer): Double;
  type
    TNumber = packed record
      case Boolean of
        False: (D: Double);
        True: (Bits: QWord);
    end;
  const
    Fraction = QWord($000FFFFFFFFFFFFF);
    OneExponent = QWord($3FF0000000000000);
    SignBit = QWord(1) shl 63;
    OddExponent = QWord(1) shl 52;
  var
    A, Scale: TNumber;
  begin
    A.D := V * Fold;
    if (Flags and Mask) <> 0 then A.D := Abs(A.D);
    { Repeat the triangular fold in each binary interval, alternating its sign. }
    if (A.D > -2) and (A.D <= 2) then
    begin
      if (Flags and (Mask shl 2)) <> 0 then
        A.D := A.D + (-1.5 * A.D) / Abs(A.D);
      Scale.Bits := A.Bits and not Fraction;
      A.Bits := (A.Bits and Fraction) or OneExponent;
    end
    else Scale.Bits := (A.Bits and SignBit) or OneExponent;
    Result := (0.5 - Abs(Abs(A.D) - 1.5)) * Scale.D;
    if (Scale.Bits and OddExponent) <> 0 then Result := -Result;
    Result := Result / Fold;
  end;

begin
  P := It^.PVar;
  Fold := OptionD(P, 40);
  Flags := OptionI(P, 80);
  X := FoldAxis(X, 1);
  Y := FoldAxis(Y, 2);
  RotateStock(Z, Y, X, P, 44);
  R := Sqr(Z) + Sqr(Y) + Sqr(X);
  SurfApply(X, Y, Z, W, SurfMultiplier(P, R, OptionD(P, 16)), It);
end;

procedure NativeABoxMod1(var X, Y, Z, W: Double; It: TPIteration3D);
var
  P: Pointer;
  Fold, R: Double;

  function FoldAxis(V, Offset: Double): Double;
  begin
    Result := Fold - Abs(Abs(V + Offset) - Fold) - Abs(Offset);
  end;

begin
  P := It^.PVar;
  SurfVaryScale(It, 48);
  Fold := OptionD(P, 40);
  X := FoldAxis(X, OptionD(P, 56));
  Y := FoldAxis(Y, OptionD(P, 64));
  Z := FoldAxis(Z, OptionD(P, 72));
  R := Sqr(Z) + Sqr(Y) + Sqr(X);
  { Mod1 adds J2 to X and J1 to Y. }
  SurfApply(Y, X, Z, W, SurfMultiplier(P, R, It^.VaryScale), It);
end;

procedure NativeABoxModKali(var X, Y, Z, W: Double; It: TPIteration3D);
var
  P: Pointer;
  R: Double;
begin
  P := It^.PVar;
  X := OptionD(P, 64) - Abs(X);
  Y := OptionD(P, 56) - Abs(Y);
  Z := OptionD(P, 48) - Abs(Z);
  W := Abs(W);
  R := Sqr(X) + Sqr(Z) + Sqr(Y);
  SurfApply(X, Y, Z, W, SurfMultiplier(P, R, OptionD(P, 16)), It);
end;

procedure SmoothBoxFold(var X, Y, Z, W: Double; It: TPIteration3D; Surface: Boolean);
var
  P: Pointer;
  Sharpness: Cardinal;
  Fold2, FixBox, MinR2, Mid, HalfWidth, Delta, T, Weight, R: Double;

  function SharpPower(V: Double; N: Cardinal): Double;
  begin
    { The stock integer power returns V for exponents zero and one. }
    if (N < 2) or Odd(N) then Result := V else Result := 1;
    N := N shr 1;
    while N <> 0 do
    begin
      V := Sqr(V);
      if Odd(N) then Result := Result * V;
      N := N shr 1;
    end;
  end;

  function FoldAxis(V: Double): Double;
  var
    A, B: Double;
  begin
    A := Abs(V);
    B := SharpPower(A, Sharpness) * FixBox;
    Result := (A + (Fold2 - A) * B) / (B + 1);
    if PInt64(@V)^ < 0 then Result := -Result;  { include negative zero }
  end;

begin
  P := It^.PVar;
  Fold2 := 2 * OptionD(P, 40);
  Sharpness := Cardinal(OptionI(P, 52));
  FixBox := OptionD(P, 60);
  X := FoldAxis(X);
  Y := FoldAxis(Y);
  if not Surface then Z := FoldAxis(Z);
  SurfVaryScale(It, 48);
  MinR2 := OptionD(P, 32);
  if MinR2 >= Double(0.99) then R := 1
  else
  begin
    Mid := (1 + MinR2) * 0.5;
    HalfWidth := (1 - MinR2) * 0.5;
    Delta := Sqr(X) + Sqr(Y) + Sqr(Z) - Mid;
    T := Abs(Delta) / HalfWidth;
    Sharpness := Cardinal(OptionI(P, 64));
    if Odd(Sharpness) then Weight := SharpPower(Sqrt(T), Sharpness)
    else Weight := SharpPower(T, Sharpness shr 1);
    Weight := Weight * OptionD(P, 72);
    R := (Weight + T) / (Weight + 1) * HalfWidth;
    if Delta < 0 then R := -R;
    R := Mid + R;
  end;
  if Surface then
  begin
    R := It^.VaryScale / R;
    W := W * R;
    X := X * R;
    Y := Y * R;
    Z := Z * R;
    // In this variant Z is the first row of the packed rotation.
    RotateStock(Z, Y, X, P, 76);
    Z := Z + It^.J3;
    Y := Y + It^.J2;
    X := X + It^.J1;
  end
  else SurfApply(X, Y, Z, W, It^.VaryScale / R, It);
end;

procedure NativeABoxSmoothFold(var X, Y, Z, W: Double; It: TPIteration3D);
begin
  SmoothBoxFold(X, Y, Z, W, It, False);
end;

procedure NativeASurfSmoothFold(var X, Y, Z, W: Double; It: TPIteration3D);
begin
  SmoothBoxFold(X, Y, Z, W, It, True);
end;

function VaryScaleRadius(X, Y, Z, AxisPower, RadiusPower: Double): Double;
{$if defined(CPUX86_64) and defined(WIN64)}
var
  Axis: TVec3D;
  Values: PDouble;
  Radius: Double;
  SavedCW, TargetCW: Word;
begin
  // The original uses exp(power * ln(abs(value))) with an x87 exponent
  // range. Preserve the three powers until the outer power has run.
  Axis[0] := X;
  Axis[1] := Y;
  Axis[2] := Z;
  Values := @Axis[0];
  {$push}
  {$asmmode intel}
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov r10, Values
    mov ecx, 3
    fldz
  @@Axis:
    fld AxisPower
    fld qword ptr [r10+rcx*8-8]
  @@Power:
    fabs; fldln2; fxch st(1); fyl2x
    fmulp st(1),st(0); fldl2e; fmulp st(1),st(0)
    fld st(0); frndint; fsub st(1),st(0); fxch st(1)
    f2xm1; fld1; faddp st(1),st(0); fscale; fstp st(1)
    test ecx,ecx
    jz @@Done
    faddp st(1),st(0)
    dec ecx
    jnz @@Axis
    fld RadiusPower
    fxch st(1)
    jmp @@Power
  @@Done:
    fstp Radius
    fnclex; fldcw SavedCW
  end ['rcx','r10'];
  {$pop}
  Result := Radius;
end;
{$else}
begin
  Result := Exp(Ln(Abs(Z)) * AxisPower) + Exp(Ln(Abs(Y)) * AxisPower)
          + Exp(Ln(Abs(X)) * AxisPower);
  Result := Exp(Ln(Result) * RadiusPower);
end;
{$endif}

procedure NativeABoxVaryScale2(var X, Y, Z, W: Double; It: TPIteration3D);
var
  P: Pointer;
  Fold, R, M: Double;

  function FoldAxis(V: Double): Double;
  begin
    if V >= Fold then Result := 2 * Fold - V
    else if V < -Fold then Result := -V - 2 * Fold
    else Result := V;
  end;

begin
  P := It^.PVar;
  SurfVaryScale(It, 48);
  Fold := OptionD(P, 40);
  X := FoldAxis(X);
  Y := FoldAxis(Y);
  Z := FoldAxis(Z);
  { A zero base makes the original logarithmic power unordered, selecting MinR. }
  if (X = 0) or (Y = 0) or (Z = 0) then M := OptionD(P, 24)
  else
  begin
    R := VaryScaleRadius(X, Y, Z, OptionD(P, 64), OptionD(P, 56));
    M := SurfMultiplier(P, R, It^.VaryScale);
  end;
  SurfApply(X, Y, Z, W, M, It);
end;
