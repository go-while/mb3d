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

function Surf2FoldAxis(V, Fold: Double; Flags, Mask: Integer): Double; inline;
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

procedure NativeAmazingSurf2(var X, Y, Z, W: Double; It: TPIteration3D);
var
  P: Pointer;
  Flags: Integer;
  Fold, R: Double;
begin
  P := It^.PVar;
  Fold := OptionD(P, 40);
  Flags := OptionI(P, 80);
  X := Surf2FoldAxis(X, Fold, Flags, 1);
  Y := Surf2FoldAxis(Y, Fold, Flags, 2);
  RotateStock(Z, Y, X, P, 44);
  R := Sqr(Z) + Sqr(Y) + Sqr(X);
  SurfApply(X, Y, Z, W, SurfMultiplier(P, R, OptionD(P, 16)), It);
end;

function ABoxMod1Fold(V, Offset, Fold: Double): Double; inline;
begin
  Result := Fold - Abs(Abs(V + Offset) - Fold) - Abs(Offset);
end;

procedure NativeABoxMod1(var X, Y, Z, W: Double; It: TPIteration3D);
var
  P: Pointer;
  Fold, R: Double;
begin
  P := It^.PVar;
  SurfVaryScale(It, 48);
  Fold := OptionD(P, 40);
  X := ABoxMod1Fold(X, OptionD(P, 56), Fold);
  Y := ABoxMod1Fold(Y, OptionD(P, 64), Fold);
  Z := ABoxMod1Fold(Z, OptionD(P, 72), Fold);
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
  StoreFormulaXMM(It, X, Y, Z, W);
end;

procedure SmoothBoxFold(var X, Y, Z, W: Double; It: TPIteration3D; Surface: Boolean);
{$if defined(CPUX86_64) and defined(WIN64)}
var
  SavedCW, TargetCW: Word;
begin
  {$push}
  {$asmmode intel}
  asm
    // Round to 53 bits but keep the x87 exponent range through both ratios.
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov r11,It; mov r10,[r11+TIteration3D.PVar]
    mov ecx,3; mov r9,X
  @@Axis:
    fld qword ptr [r9]; fabs; fld st(0)
    mov eax,[r10-52]
  @@Power:
    // ST = base, original magnitude, ... . Zero and one leave the base
    // unchanged. Each square consumes one more bit (at most 31 squares).
    shr eax,1; jz @@Powered
    jnc @@Even
    fld st(0); jmp @@Square
  @@Even:
    fld1; fxch st(1)
  @@Square:
    fmul st(0),st(0)
    shr eax,1; jnc @@NextBit
    fmul st(1),st(0)
  @@NextBit:
    test eax,eax; jnz @@Square
    fstp st(0)
  @@Powered:
    test ecx,ecx; jz @@BallRatio
    // B = |axis|^sharpness * FixBox. Keep B for the denominator.
    fmul qword ptr [r10-60]; fxch st(1)
    fld qword ptr [r10-40]; fadd st(0),st(0); fsub st(0),st(1)
    fmul st(0),st(2); faddp st(1),st(0)
    fld1; faddp st(2),st(0); fdivrp st(1),st(0)
    test byte ptr [r9+7],$80; jz @@NextAxis
    fchs
  @@NextAxis:
    dec ecx; jz @@Vary
    mov r9,Y; cmp ecx,2; je @@Axis
    mov r9,Z; cmp Surface,0; je @@Axis
    fld qword ptr [r9]
  @@Vary:
    // ST = Z, Y, X. Only VaryScale is stored before the radius calculation.
    cmp dword ptr [r11+TIteration3D.bFirstIt],0; jg @@Update
    inc dword ptr [r11+TIteration3D.bFirstIt]
    fld qword ptr [r10-16]; fstp qword ptr [r11+TIteration3D.VaryScale]
  @@Update:
    fld qword ptr [r11+TIteration3D.VaryScale]
    fld1; fld st(1); fabs; fsubrp st(1),st(0)
    fmul qword ptr [r10-48]; faddp st(1),st(0)
    fstp qword ptr [r11+TIteration3D.VaryScale]
    fld qword ptr [r10-32]; fcomp qword ptr [r10]
    fnstsw ax; test ah,1; jnz @@Ball
    fld1; jmp @@Scale
  @@Ball:
    fld st(2); fmul st(0),st(0)
    fld st(2); fmul st(0),st(0); faddp st(1),st(0)
    fld st(1); fmul st(0),st(0); faddp st(1),st(0)
    fld1; fadd qword ptr [r10-32]; fmul qword ptr [r10-8]
    fld1; fsub qword ptr [r10-32]; fmul qword ptr [r10-8]
    fxch st(2); fsub st(0),st(1)
    ftst; fnstsw ax; mov edx,eax
    fabs; fdiv st(0),st(2); fld st(0)
    // ECX = 0 selects the ball continuation. Odd powers use sqrt(T)^N,
    // even powers use T^(N div 2). The accumulator fills the eighth slot.
    xor ecx,ecx; mov eax,[r10-64]
    shr eax,1; jnc @@Power
    fsqrt; rcl eax,1; jmp @@Power
  @@BallRatio:
    // ST = power, T, midpoint, half-width, Z, Y, X. EDX holds FTST's C0.
    fmul qword ptr [r10-72]
    fld1; fadd st(0),st(1); fxch st(2); faddp st(1),st(0)
    fdivrp st(1),st(0); fmulp st(2),st(0); fxch st(1)
    test edx,$100; jz @@AddMid
    fchs
  @@AddMid:
    faddp st(1),st(0)
  @@Scale:
    fld qword ptr [r11+TIteration3D.VaryScale]; fdivrp st(1),st(0)
    mov r9,W; fld qword ptr [r9]; fmul st(0),st(1); fstp qword ptr [r9]
    fmul st(3),st(0); fmul st(2),st(0); fmulp st(1),st(0)
    cmp Surface,0; je @@Translate
    // Packed Single rotation operates on Z, Y, X without coordinate spills.
    fld st(0); fmul dword ptr [r10-100]
    fld st(2); fmul dword ptr [r10-104]; faddp st(1),st(0)
    fld st(3); fmul dword ptr [r10-108]; faddp st(1),st(0)
    fld st(1); fmul dword ptr [r10-76]
    fld st(3); fmul dword ptr [r10-80]; faddp st(1),st(0)
    fld st(4); fmul dword ptr [r10-84]; faddp st(1),st(0)
    fxch st(2); fmul dword ptr [r10-88]
    fxch st(3); fmul dword ptr [r10-92]; faddp st(3),st(0)
    fxch st(3); fmul dword ptr [r10-96]; faddp st(2),st(0)
  @@Translate:
    mov r9,Z; fadd qword ptr [r11+TIteration3D.J3]; fstp qword ptr [r9]
    mov r9,Y; fadd qword ptr [r11+TIteration3D.J2]; fstp qword ptr [r9]
    mov r9,X; fadd qword ptr [r11+TIteration3D.J1]; fstp qword ptr [r9]
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r9','r10','r11'];
  {$pop}
end;
{$else}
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
{$endif}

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
