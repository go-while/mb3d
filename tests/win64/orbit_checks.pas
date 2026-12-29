program orbit_checks;

{$mode delphi}
{$apptype console}

{ Use the application's Lazarus unit paths and defines on both targets.
  The i386 build exercises the original formula assembly. }
uses Interfaces, SysUtils, Math, TypeDefinitions, Math3D, formulas, CustomFormulas, DivUtils, Calc;

var
  CF: TCustomFormula;
  It: TIteration3Dext;

procedure Check(OK: Boolean; const What: string);
begin
  if OK then Exit;
  WriteLn('FAIL ', What);
  Halt(1);
end;

procedure Prepare(Number: Integer; Options: array of Double);
begin
  { Parse the built-in formula and pack its options just as for a scene.
    Keep CF alive while the callback uses its aligned constants. }
  ParseCFfromOld(Number, @CF, Options);
  FillCustomVBufWithVars(@CF, Options);
  It := Default(TIteration3Dext);
  It.fHybrid[0] := ThybridIteration2(CF.pCodePointer);
  It.fHPVar[0] := CF.pConstPointer16;
  It.DEoption := CF.iDEoption;
  It.nHybrid[0] := 1;
  It.maxIt := 1;
  It.RStop := 256;
  It.LNRStop := Ln(Ln(16.0));
  It.fHln[0] := 1 / Ln(2.0);
  It.DoJulia := True;
  It.Ju1 := 1/16;
  It.Ju2 := -1/8;
  It.Ju3 := 3/16;
  It.Ju4 := -7/16;
end;

procedure Multiply(var Re, Im: Double; X, Y: Double);
var
  T: Double;
begin
  T := Re * X - Im * Y;
  Im := Re * Y + Im * X;
  Re := T;
end;

// The sample at +Z is the first off-center evaluation in both normal
// calculations. Read its argument before any smoothing or packing.
var
  PositiveZ: Double;

function SampleDistance(P: TPIteration3Dext; Params: Pointer): Double;
begin
  if P.C3 > 0 then PositiveZ := P.C3;
  Result := P.C3;
end;

procedure SampleSmooth(P: TPIteration3D);
begin
  if P.C3 > 0 then PositiveZ := P.C3;
  P.SmoothItD := P.C3;
end;

procedure CheckNormalStep;
const
  Expected: QWord = $3FDCCCCCCCCCCCCD; // 0.45
  // BulboxCut at pixel (56, 48) of the 96 by 72 reference.
  Direction: array[0..2] of QWord = (
    $C0394F9408000000, $C036E6D3C0000000, $C00A3D8BC0000000);
var
  M: TMCTparameter;
  Light: TsiLight5;
  Point: TIteration3Dext;
  NN: Single;
  Bits: QWord;
  N, VX, VY: TVec3D;
  CW: Word;
  J: Integer;
begin
  M := Default(TMCTparameter);
  Point := Default(TIteration3Dext);
  Light := Default(TsiLight5);
  M.pIt3Dext := @Point;
  M.mPsiLight := @Light;
  M.CalcDE := SampleDistance;
  M.mMandFunction := SampleSmooth;
  for J := 0 to 2 do M.Vgrads[J,J] := 1;
  M.DEstop := 1;
  M.mZZ := 2;
  M.mctDEstopFactor := 1;
  CW := Get8087CW;
  Set8087CW($027F);
  try
    PositiveZ := 0;
    RMCalculateNormals(@M, NN);
    Move(PositiveZ, Bits, SizeOf(Bits));
    Check(Bits = Expected, 'DE normal step');
    PositiveZ := 0;
    RMCalculateNormalsOnSmoothIt(@M, NN);
    Move(PositiveZ, Bits, SizeOf(Bits));
    Check(Bits = Expected, 'smooth normal step');
    Move(Direction[0], N[0], SizeOf(Direction));
    CreateXYVecsFromNormals(@N, @VX, @VY);
    Move(VX[0], Bits, SizeOf(Bits));
    Check(Bits = $3FE01684826B28C8, 'surface tangent');
    Check((Point.C1 = 0) and (Point.C2 = 0) and (Point.C3 = 0), 'normal origin');
  finally
    Set8087CW(CW);
  end;
end;

procedure CheckPowers;
var
  N: Integer;
  U, V, A, B, RhoN: Double;
  Name: string;
begin
  { For (3/8, -4/8, 5/16), rho = 5/8 and z/rho = 1/2.
    Take complex powers of x+iy and 1+i*z/rho independently. The
    products, including rho^n, are exactly representable through n=8. }
  U := 1;
  V := 0;
  A := 1;
  B := 0;
  RhoN := 1;
  for N := 1 to 8 do
  begin
    Multiply(U, V, 3/8, -4/8);
    Multiply(A, B, 1, 1/2);
    RhoN := RhoN * (5/8);
    if N = 1 then Continue;
    Prepare(0, [N, -1.5]);
    It.C1 := 3/8;
    It.C2 := -4/8;
    It.C3 := 5/16;
    doHybridPas(@It.C1);
    Name := 'power ' + IntToStr(N);
    Check(It.x = U * A + 1/16, Name + ' x');
    Check(It.y = V * A - 1/8, Name + ' y');
    Check(It.z = -1.5 * RhoN * B + 3/16, Name + ' z');
    Check((It.ItResultI = 1) and (It.w = 0), Name + ' state');
  end;
end;

procedure CheckQuaternion;
begin
  Prepare(2, [-1.5, 5/16]);
  It.PVar := It.fHPVar[0];
  It.J1 := It.Ju1;
  It.J2 := It.Ju2;
  It.J3 := It.Ju3;
  It.J4 := It.Ju4;
  It.x := 1/2;
  It.y := -1/4;
  It.z := 3/4;
  It.w := -1/8;
  { The callback receives C1, with J4 in the extended record before it.
    Keep x,y,z,w contiguous for the i386 callbacks. }
  It.fHybrid[0](It.x, It.y, It.z, It.w, @It.C1);
  Check((It.x = -21/64) and (It.y = -9/16), 'quaternion x,y');
  Check(It.z = 27/32, 'quaternion YW multiplier');
  Check(It.w = -5/8, 'quaternion W add and J4');
end;

procedure CheckOtherBuiltins;
  procedure Step(X, Y, Z: Double);
  begin
    It.C1 := X;
    It.C2 := Y;
    It.C3 := Z;
    doHybridPas(@It.C1);
    Check(It.ItResultI = 1, 'single step');
  end;
  procedure Position(const Name: string; X, Y, Z: Double);
  begin
    { Allow rounding of the trigonometric functions at pi and pi/2. }
    Check((Abs(It.x-X) < 1E-14) and (Abs(It.y-Y) < 1E-14) and
      (Abs(It.z-Z) < 1E-14), Name);
  end;
begin
  { For (1/2, 0, 3/8), z^2 = 9/64. Squaring x+i*z gives
    7/64 + 3/8*i. Julia adds (1/16, -1/8, 3/16). }
  Prepare(1, [2.0, 1.25]);
  Step(1/2, 0, 3/8);
  Position('real power', 11/64, -1/8, 21/32);

  Prepare(3, [-2.0, 3.0]);
  Step(1/2, -1/8, 3/8);
  Position('tricorn', 5/32, -1/4, 3/16);

  { The inner Bulbox step divides the square by two and negates Z. }
  Prepare(5, [2.0, 0.5, 1.0, 2.0, 2.0, 1.9]);
  Step(1/2, 0, 3/8);
  Position('bulbox inner', 15/128, -1/8, 0);
  Step(3.0, 0, 0);
  Position('bulbox outer', -31/16, -1/8, 3/16);

  { Folding 3/2 to 1/2 must call the power callback in the options. }
  Prepare(6, [2.0, 1.25, 1.0]);
  Step(3/2, 0, 3/8);
  Position('folding power', 11/64, -1/8, 21/32);

  Prepare(9, [2.0, 1.25, 1.0, 0.0, 1.0, 2.0, 0.0, 0.0]);
  Step(1/2, 0, 3/8);
  Position('Aexion C', -3/64, -1/2, 3/16);
  Check((Abs(It.J1+1/(8*Sqrt(10.0))) < 1E-14) and
    (Abs(It.J2+3/(8*Sqrt(10.0))) < 1E-14) and
    (Abs(It.J3-Sqrt(10.0)/8) < 1E-14), 'rotated Julia C');
end;

procedure CheckBoxStep(const Name: string; Scale, X, Y, Z, FX, FY, FZ, Factor: Double);
const
  DoubleEpsilon = 1.0 / (Int64(1) shl 52);
var
  D, Radius2, Trap: Double;
begin
  Prepare(4, [Scale, 0.5, 1.0]);
  It.C1 := X;
  It.C2 := Y;
  It.C3 := Z;
  D := doHybridPasDE(@It.C1);
  Check(It.ItResultI = 1, Name + ' count');
  Check(It.w = Factor, Name + ' signed derivative');
  FX := FX * Factor + 1/16;
  FY := FY * Factor - 1/8;
  FZ := FZ * Factor + 3/16;
  Check((It.x = FX) and (It.y = FY) and (It.z = FZ), Name + ' Julia result');
  Radius2 := Sqr(FX) + Sqr(FY) + Sqr(FZ);
  Trap := Sqr(X) + Sqr(Y) + Sqr(Z);
  Check((It.Rold = Trap) and (It.Rout = Radius2), Name + ' radii');
  if Radius2 < Trap then Trap := Radius2;
  Check(It.OTrap = Trap, Name + ' trap');
  { The scale is a power of two. Allow two double epsilons for rounding
    the square root to Double and squaring it again. }
  Check((D > 0) and (Abs(Sqr(D * Factor) - Radius2) <= Radius2 * 2 * DoubleEpsilon),
    Name + ' DE');
end;

// Match the control word in a render worker. The original callbacks keep
// intermediate squares in x87 registers even below the binary64 range.
procedure CheckBuiltinRange;
var
  Bits: QWord;
  Tiny: Double;
  CW: Word;

  procedure SetPoint(X, Y, Z: Double);
  begin
    It.PVar := It.fHPVar[0];
    It.x := X;
    It.y := Y;
    It.z := Z;
    It.w := 1.125;
    It.Rout := Sqr(X) + Sqr(Y) + Sqr(Z);
  end;

begin
  Bits := QWord(423) shl 52;
  Move(Bits, Tiny, SizeOf(Tiny)); // 2^-600
  CW := Get8087CW;
  Set8087CW($027F);
  try
    Prepare(0, [8, -1]);
    SetPoint(Tiny, 0, 1);
    HybridIntP8(It.x, It.y, It.z, It.w, @It.C1);
    Check((It.z = 8 * Tiny) and (It.w = 1.125), 'eighth power near axis');

    Prepare(5, [2, 0.5, 1, 1, 2, 0]);
    SetPoint(Tiny, 0, 1);
    HybridItIntPow2scale(It.x, It.y, It.z, It.w, @It.C1);
    Check((It.x = -1) and (It.y = 0) and (It.z = -2 * Tiny),
      'scaled square near axis');
    SetPoint(0, 0, 1);
    HybridItIntPow2scale(It.x, It.y, It.z, It.w, @It.C1);
    Check(IsNan(It.x) and IsNan(It.y), 'scaled square undefined azimuth');

    // The two absolute values round before the subtraction on i386.
    // 0.1 is inside the fold, yet the folded value is not exactly 0.1.
    SetPoint(0.1, 0, 0);
    HybridCube(It.x, It.y, It.z, It.w, @It.C1);
    Move(It.x, Bits, SizeOf(Bits));
    Check((Bits = $3FE99999999999A0) and (It.w = 1.125), 'box fold');
    SetPoint(0.1, 0, 0);
    HybridCubeDE(It.x, It.y, It.z, It.w, @It.C1);
    Move(It.x, Bits, SizeOf(Bits));
    Check((Bits = $3FE99999999999A0) and (It.w = 9), 'analytic box fold');
    Check(Get8087CW = $027F, 'built-in precision');

    // The fold, and in the second case the scaled result, exceed the
    // binary64 range before the Julia term brings the value back.
    Prepare(4, [1, 0.5, 1]);
    SetPoint(1e308, 0, 0);
    It.J1 := It.x;
    HybridCube(It.x, It.y, It.z, It.w, @It.C1);
    Check((It.x = 0) and (It.w = 1.125), 'large fold cancellation');
    Prepare(4, [2, 0.5, 1]);
    SetPoint(0, 1e308, 0);
    It.J2 := It.y;
    HybridCubeDE(It.x, It.y, It.z, It.w, @It.C1);
    Check((It.y = -It.J2) and (It.w = 2.25), 'large analytic fold');

    {$ifdef WIN64}
    Prepare(4, [2, 0.5, 1]);
    SetPoint(0.5, 0, 0);
    // Distinguish the inner branch from inversion at exactly MinR^2.
    PDouble(PByte(It.PVar) - 24)^ := 7;
    HybridCubeDE(It.x, It.y, It.z, It.w, @It.C1);
    Check((It.x = 4) and (It.w = 9), 'box minimum radius equality');
    // Each small square is below half an ulp at 0.25. Adding Z and Y
    // first advances the radius by one ulp, changing the derivative.
    SetPoint(0.5, 5/1073741824, -5/1073741824);
    It.w := 1;
    HybridCubeDE(It.x, It.y, It.z, It.w, @It.C1);
    Check(PQWord(@It.w)^ = $401FFFFFFFFFFFFE, 'box Z/Y/X radius');

    Prepare(4, [-2, 0.5, 1]);
    SetPoint(0, 0, 0);
    PQWord(@It.x)^ := QWord($8000000000000000);
    PQWord(@It.J1)^ := PQWord(@It.x)^;
    PQWord(@It.y)^ := 1;
    HybridCubeDE(It.x, It.y, It.z, It.w, @It.C1);
    Check((PQWord(@It.x)^ = QWord($8000000000000000)) and
      (PQWord(@It.y)^ = 0) and (It.w = -9), 'box signed zero and subnormal');
    SetPoint(0.25, NaN, -0.5);
    HybridCubeDE(It.x, It.y, It.z, It.w, @It.C1);
    Check((It.x = -0.5) and IsNaN(It.y) and (It.z = 1) and
      (It.w = -2.25), 'box unordered radius');
    Prepare(4, [2, 0.5, 1]);
    // Overlapping arguments must retain the sequential stores of BoxStep.
    SetPoint(0.25, 0.5, 0);
    HybridCubeDE(It.x, It.x, It.z, It.w, @It.C1);
    Check((It.x = 16) and (It.y = 0.5) and (It.w = 9), 'box aliased coordinates');
    // Here the minimum radius shares Y. Its folded value is zero.
    SetPoint(1, 2, 0);
    It.PVar := PByte(@It.x) + 40;
    HybridCubeDE(It.x, It.y, It.z, It.w, @It.C1);
    Check((It.x = 1.125) and (It.y = 0) and (It.w = 1.265625), 'box aliased options');

    // Check that a call from outside a render worker restores its mode.
    Set8087CW($037F);
    SetPoint(1e308, 0, 0);
    HybridCube(It.x, It.y, It.z, It.w, @It.C1);
    Check(Get8087CW = $037F, 'large fold restored precision');
    Prepare(0, [8, -1]);
    SetPoint(Tiny, 0, 1);
    HybridIntP8(It.x, It.y, It.z, It.w, @It.C1);
    Check(Get8087CW = $037F, 'power restored precision');
    Prepare(5, [2, 0.5, 1, 1, 2, 0]);
    SetPoint(Tiny, 0, 1);
    HybridItIntPow2scale(It.x, It.y, It.z, It.w, @It.C1);
    Check(Get8087CW = $037F, 'scaled square restored precision');
    {$endif}
  finally
    Set8087CW(CW);
  end;
end;


procedure CheckBoxScale(S: Integer);
var
  Name: string;
begin
  Name := 'box scale ' + IntToStr(S);
  { Explicit folded coordinates give squared radii 3/32, 1/2 and 29/16. }
  CheckBoxStep(Name + ' inner', S, 15/8, -7/4, 1/8, 1/8, -1/4, 1/8, 4*S);
  CheckBoxStep(Name + ' inversion', S, 1.5, -2.5, 0, 0.5, 0.5, 0, 2*S);
  CheckBoxStep(Name + ' outer', S, 3, -1.5, 0.75, -1, -0.5, 0.75, S);
end;

procedure CheckSmoothLimits;
var
  Bits: Cardinal;
begin
  It := Default(TIteration3Dext);
  It.ItResultI := 61;
  It.LNRStop := 0;
  It.Rold := 4;
  It.Rout := 4;
  CalcSmoothIterations(@It.C1, 0);
  Move(It.SmoothItD, Bits, 4);
  Check(Bits = $7F800000, 'equal escape radii with positive interpolation');
  It.Rold := 16;
  It.Rout := 16;
  CalcSmoothIterations(@It.C1, 0);
  Move(It.SmoothItD, Bits, 4);
  Check(Bits = Cardinal($FF800000), 'equal escape radii with negative interpolation');
  It.Rold := 0;
  It.Rout := 1 + 1/4194304;
  It.fHln[0] := 2;
  CalcSmoothIterations(@It.C1, 0);
  Check(It.SmoothItD = 61, 'legacy high word near the unit radius');
end;

procedure CheckLightFields;
var
  MCT: TMCTparameter;
  Light: TsiLight5;
  Sample: Single;
  Value: Word;
begin
  {$ifdef CPUI386}
  // The non-SSE fallback has a different rule for unordered inputs.
  if not SupportSSE then Exit;
  {$endif}
  Sample := NaN;
  Value := 1;
  MinMaxClip15bit(Sample, Value);
  Check(Value = 32767, 'invalid smooth gradient');
  Sample := -Infinity;
  MinMaxClip15bit(Sample, Value);
  Check(Value = 0, 'negative infinite smooth gradient');
  MCT := Default(TMCTparameter);
  It := Default(TIteration3Dext);
  Light := Default(TsiLight5);
  MCT.mPsiLight := @Light;
  MCT.pIt3Dext := @It;
  It.OTrap := NaN;
  RMdoColor(@MCT);
  Check(Light.OTrap = 32767, 'invalid orbit trap');
  It.OTrap := 1.5;
  RMdoColor(@MCT);
  Check(Light.OTrap = 6144, 'ordinary orbit trap');
end;

procedure CheckEscape;
var
  D, Smooth: Double;
  General: TIteration3Dext;
  GeneralD: Double;
begin
  Prepare(4, [2.0, 0.5, 1.0]);
  It.DoJulia := False;
  It.C1 := 6.5;
  It.CalcSIT := True;
  It.maxIt := 12;
  General := It;
  { 6.5 -> -2.5 -> 10.5 -> -10.5 -> 23.5, factors 2,8,2,2.
    The trap is the first step, and the escaping step contributes to w. }
  D := doHybridPasDE(@It.C1);
  // An empty second slot forces the general loop with the same orbit.
  General.EndTo := 1;
  GeneralD := doHybridPasDE(@General.C1);
  General.EndTo := 0;
  Check((It.bTmp = 0) and CompareMem(@D, @GeneralD, SizeOf(D)) and
    CompareMem(@It, @General, SizeOf(It)), 'single box matches general hybrid');
  Check((It.ItResultI = 4) and (It.x = 23.5) and (It.y = 0) and (It.z = 0),
    'escape count and position');
  Check((It.w = 64) and (D = 47/128), 'escape derivative and DE');
  Check((It.Rold = 110.25) and (It.Rout = 552.25) and (It.OTrap = 6.25),
    'escape radii and trap');
  { Interpolate from step three with the stored Single log-log bailout.
    SmoothItD is also Single, with one ULP of 2^-22 in [2,4). }
  Smooth := 3 + (It.LNRStop - Ln(Ln(10.5))) / Ln(Ln(23.5) / Ln(10.5));
  Check(Abs(It.SmoothItD - Smooth) <= 1/4194304, 'escape smooth count');
end;

var
  ShadowCalls: Integer;
  InitialDE, FirstMove: Double;

function ShadowSample(I: TPIteration3Dext; MCT: Pointer): Double;
begin
  Inc(ShadowCalls);
  Check(ShadowCalls <= 64, 'shadow failed to advance');
  I^.ItResultI := 1;
  if ShadowCalls = 1 then Exit(InitialDE);
  if ShadowCalls = 2 then FirstMove := -I^.C3;
  Result := 100;
end;

procedure CheckShadowStep(Soft: Boolean; Distance, Cap: Double; Blocked: Boolean);
var
  M: TMCTparameter;
  I: TIteration3Dext;
  L: TLightVals;
  P: TSiLight5;
  K: Integer;
begin
  M := Default(TMCTparameter);
  L := Default(TLightVals);
  I := Default(TIteration3Dext);
  P := Default(TSiLight5);
  M.PLvals := @L;
  M.pIt3Dext := @I;
  M.CalcDE := ShadowSample;
  for K := 0 to 2 do M.VGrads[K,K] := 1;
  M.iMandWidth := 8;
  M.iMandHeight := 6;
  M.StepWidth := 1;
  M.mVgradsFOV[2] := 1;
  M.HSvecs[0][2] := 1;
  M.sHSmaxLengthMultiplier := 1;
  M.SoftShadowRadius := 1;
  M.DEstop := 0.5;
  M.sZstepDiv := 1;
  M.mctMH04ZSD := Cap;
  M.MaxItsResult := 4;
  M.calcHardShadow := 7;
  if Soft then M.calcHardShadow := M.calcHardShadow or 256;
  P.Shadow := 123;
  InitialDE := Distance;
  ShadowCalls := 0;
  FirstMove := 0;
  CalcHS(@M, @P, 2);
  Check((I.C3 = 0) and (P.Shadow and $3FF = 123), 'shadow origin and fog');
  if Soft then
    Check((P.Shadow and $FC00 = 0) = Blocked, 'soft shadow visibility')
  else
    Check((P.Shadow and $400 <> 0) = Blocked, 'hard shadow visibility');
  if Blocked then Check(ShadowCalls = 1, 'shadow retried an invalid step')
  else Check(FirstMove = Distance, 'positive shadow step changed');
end;

procedure CheckReflectionShadows;
var Soft: Boolean;
begin
  for Soft := False to True do
  begin
    CheckShadowStep(Soft, -0.5, 8, True);
    CheckShadowStep(Soft, 0, 8, True);
    CheckShadowStep(Soft, 1e-30, 8, True);
    CheckShadowStep(Soft, 1, 0, True);
    CheckShadowStep(Soft, 0.03125, 8, False);
    CheckShadowStep(Soft, 1, 8, False);
  end;
end;

begin
  IniCustomF(@CF);
  CheckBuiltinRange;
  CheckNormalStep;
  CheckPowers;
  CheckQuaternion;
  CheckOtherBuiltins;
  CheckBoxScale(2);
  CheckBoxScale(-2);
  CheckEscape;
  CheckSmoothLimits;
  CheckLightFields;
  CheckReflectionShadows;
  FreeCF(@CF);
  WriteLn('PASS all eight built-ins and Amazing Box DE, pointer bytes=', SizeOf(Pointer));
end.
