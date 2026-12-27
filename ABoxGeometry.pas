unit ABoxGeometry;

{$mode delphi}

interface

uses Math3D, TypeDefinitions;

type
  { Prepared once, read-only while tracing. The camera basis is scaled to
    one pixel on the start plane, just as in GetMCTparasFromHeader. }
  TABoxScene = record
    Width, Height, MaxIterations, MinIterations, RefineSteps: Integer;
    StepWidth, EndDepth, FOVy, Scale, MinRadius2, InnerScale, Fold: Double;
    Basis: TMatrix3;
    Start: TVec3D;
    FOVXmul, Bailout2, DEScale, DEStop, StopFactor, StepFactor, StepLimit: Single;
    LogLogBailout: Single;
  end;
  TABoxOrbit = record
    Iterations: Integer;
    Radius2, Previous2, OrbitTrap: Double;
  end;
  TABoxHit = record
    Position, Normal, Direction: TVec3D;
    Depth, OrbitTrap: Double;
    Iterations: Integer;
  end;

function InitABoxScene(Header: TMandHeader10; const Addon: THeaderCustomAddon;
  Width, Height: Integer; out Scene: TABoxScene; out Error: string): Boolean;
{ Raw doHybridPasDE result in world units, before scaling and clamping. }
function ABoxDistance(const Scene: TABoxScene; const Position: TVec3D;
  out Orbit: TABoxOrbit): Double;
{ Zero-based coordinates. Depth is world distance along the ray from its
  start plane. Both unit vectors are in world space, Direction points in. }
function TraceABoxPixel(const Scene: TABoxScene; X, Y: Integer; out Hit: TABoxHit): Boolean;

implementation

uses Math, SysUtils, MandHeaderIO;

function Within(Value, Lower, Upper: Double): Boolean;
begin
  Result := not IsNan(Value) and (Value >= Lower) and (Value <= Upper);
end;

function InitABoxScene(Header: TMandHeader10; const Addon: THeaderCustomAddon;
  Width, Height: Integer; out Scene: TABoxScene; out Error: string): Boolean;
var
  I, J: Integer;
  Mid: TVec3D;
  Z, CameraDistance: Double;
begin
  Result := False;
  Scene := Default(TABoxScene);
  ApplyMandRenderDefaults(Header);
  { iFCount is a text export hint. Binary scenes have six slots. }
  Error := 'Expected the alternating formula range to start and end at slot 0';
  if Addon.bOptions1 <> 0 then Exit;
  // Before ID 42 the repeat slot came from the header. The end slot
  // follows from the iteration counts, checked below.
  if Header.MandId < 42 then
  begin
    if Header.bVolLightNr <> 0 then Exit;
  end
  else if Addon.bHybOpt1 <> 0 then Exit;
  Error := 'Only exterior rendering with analytical DE enabled is supported';
  if (Addon.bOptions2 and 7) <> 0 then Exit;
  Error := 'Only slot 0 may contain an active formula';
  for I := 1 to High(Addon.Formulas) do
    if Addon.Formulas[I].iItCount <> 0 then Exit;
  with Addon.Formulas[0] do
  begin
    Error := 'Expected built-in Amazing Box (ID 4) with iteration count 1 in slot 0';
    if (iFnr <> 4) or (iItCount <> 1) then Exit;
    Error := 'Expected Amazing Box options Scale, Min R and Fold';
    if (iOptionCount <> 3) or (byOptionType[0] <> 0) or
       (byOptionType[1] <> 7) or (byOptionType[2] <> 11) then Exit;
    Error := 'Unsupported Amazing Box scale, minimum radius or fold';
    if not Within(Abs(dOptionValue[0]), 1, 1e6) or
       not Within(dOptionValue[1], 1e-40, 1) or
       not Within(dOptionValue[2], 0, 1e6) then Exit;
    Scene.Scale := dOptionValue[0];
    Scene.MinRadius2 := Sqr(dOptionValue[1]);
    Scene.InnerScale := Scene.Scale / Scene.MinRadius2;
    Scene.Fold := dOptionValue[2];
  end;

  Error := 'Only standard 3D camera matrices without stereo or tiling are supported';
  if (Header.bCalc3D = 0) or (Header.bPlanarOptic <> 0) or (Header.bStereoMode <> 0) or
     (Header.TilingOptions <> 0) or ((Header.bNewOptions and 1) <> 0) then Exit;
  Error := 'Julia mode and cutting planes are unsupported';
  if (Header.bIsJulia <> 0) or (Header.bCutOption <> 0) then Exit;
  Error := 'Only deterministic standard steps and unsmoothed normals are supported';
  if Header.iOptions <> 0 then Exit;
  Error := 'Unsupported iteration count, derivative range or bailout';
  { Include the extra iteration used by RMdoBinSearchIt. Bound the largest
    possible product of the per-iteration scale factors in a Double. }
  if (Header.Iterations < 1) or (Header.Iterations > 1024) or
     ((Header.Iterations + 1) * Ln(Abs(Scene.InnerScale)) > 700) or
     not Within(Header.RStop, 1.000001, 1e12) then Exit;
  Scene.MaxIterations := Header.Iterations;
  Scene.MinIterations := Min(Header.Iterations, Integer(Header.MinimumIterations));
  Scene.RefineSteps := Header.bStepsafterDEStop;
  Scene.Bailout2 := Sqr(Header.RStop);
  Scene.LogLogBailout := Ln(Ln(Header.RStop));

  Error := 'Invalid or unsupported camera or march parameters';
  if (Width <= 0) or (Height <= 0) or not Within(Header.dZoom, 1e-12, 1e12) or
     not Within(Header.dFOVy, 0, 180) or not Within(Header.dZstart, -1e12, 1e12) or
     not Within(Header.dZend, -1e12, 1e12) or (Header.dZend <= Header.dZstart) or
     not Within(Header.sDEstop, 0.001, 1e6) or not Within(Header.mZstepDiv, 0.001, 1) or
     not Within(Header.sRaystepLimiter, 0, 1e6) then Exit;
  Mid := MakeVec(Header.dXmid, Header.dYmid, Header.dZmid);
  for I := 0 to 2 do
  begin
    if not Within(Mid[I], -1e12, 1e12) then Exit;
    for J := 0 to 2 do
      if not Within(Header.hVGrads[I,J], -1e30, 1e30) then Exit;
    if DotOfVectors(@Header.hVGrads[I], @Header.hVGrads[I]) < 1e-60 then Exit;
    for J := 0 to I - 1 do
      if Abs(DotOfVectorsNormalize(@Header.hVGrads[I], @Header.hVGrads[J])) > 1e-6 then Exit;
  end;
  Scene.Width := Width;
  Scene.Height := Height;
  Scene.StepWidth := 2.1345 / (Header.dZoom * Width);
  Scene.EndDepth := (Header.dZend - Header.dZstart) / Scene.StepWidth;
  Scene.FOVy := Header.dFOVy * Pid180;
  Scene.FOVXmul := Scene.FOVy / Height;
  Scene.Basis := NormaliseMatrixTo(Scene.StepWidth, @Header.hVGrads);
  Z := (Header.dZstart - Header.dZmid) / Scene.StepWidth;
  for I := 0 to 2 do
    Scene.Start[I] := Mid[I] + Z * Scene.Basis[2,I]
      - Height * 0.5 * Scene.Basis[1,I] - Width * 0.5 * Scene.Basis[0,I];

  { GetMCTparasFromHeader, single formula with DE option 11. Preserve the
    Single rounding of the scale before conversion to pixel units. }
  if Scene.Scale < 0 then Scene.DEScale := 0.65
  else Scene.DEScale := (Scene.Scale * 1.2 + 1) / Scene.Scale;
  Scene.DEScale := Scene.DEScale / Scene.StepWidth;
  Scene.DEStop := Header.sDEstop;
  Scene.StepFactor := Header.mZstepDiv;
  Scene.StepLimit := Max(Width, Height) * 0.5 * Sqrt(Scene.StepFactor + s0001)
    * Max(s001, Header.sRaystepLimiter);
  if Header.bVaryDEstopOnFOV <> 0 then
  begin
    CameraDistance := s001 * Height / (Sin(s001) * Max(d1d65535, Scene.FOVy));
    Scene.StopFactor := Scene.EndDepth / (CameraDistance * Max(d1d6, Scene.EndDepth));
  end;
  Error := '';
  Result := True;
end;

function Iterate(const Scene: TABoxScene; const Position: TVec3D;
  Limit: Integer; out Orbit: TABoxOrbit): Double;
var
  V: TVec3D;
  I: Integer;
  R2, Factor, W: Double;
begin
  { formulas.HybridCubeDE and doHybridPasDE. The initial point is C.
    W is a product, including the scale on the escaping iteration. }
  V := Position;
  W := 1;
  Orbit.Iterations := 0;
  Orbit.Radius2 := SqrLengthOfVec(V);
  Orbit.OrbitTrap := Orbit.Radius2;
  repeat
    Orbit.Previous2 := Orbit.Radius2;
    for I := 0 to 2 do
      if V[I] > Scene.Fold then V[I] := 2 * Scene.Fold - V[I]
      else if V[I] < -Scene.Fold then V[I] := -2 * Scene.Fold - V[I];
    R2 := Sqr(V[2]) + Sqr(V[1]) + Sqr(V[0]);
    if R2 < Scene.MinRadius2 then Factor := Scene.InnerScale
    else if R2 < 1 then Factor := Scene.Scale / R2
    else Factor := Scene.Scale;
    W := W * Factor;
    for I := 0 to 2 do V[I] := V[I] * Factor + Position[I];
    Inc(Orbit.Iterations);
    Orbit.Radius2 := SqrLengthOfVec(V);
    if Orbit.Radius2 < Orbit.OrbitTrap then Orbit.OrbitTrap := Orbit.Radius2;
  until (Orbit.Iterations >= Limit) or (Orbit.Radius2 > Scene.Bailout2);
  Result := Sqrt(Orbit.Radius2) / Abs(W);
end;

function ABoxDistance(const Scene: TABoxScene; const Position: TVec3D;
  out Orbit: TABoxOrbit): Double;
begin
  Result := Iterate(Scene, Position, Scene.MaxIterations, Orbit);
end;

function SmoothCount(const Scene: TABoxScene; const P: TVec3D): Single;
var
  Orbit: TABoxOrbit;
  D: Double;
begin
  Iterate(Scene, P, Scene.MaxIterations + 1, Orbit);
  Result := Orbit.Iterations;
  if (Orbit.Radius2 <= 1) or (Orbit.Radius2 = Orbit.Previous2) then Exit;
  D := Ln(0.5 * Ln(Orbit.Radius2));
  if Orbit.Previous2 <= 1 then
    Result := Orbit.Iterations + Scene.LogLogBailout - D / Ln(2.0)
  else
    Result := Orbit.Iterations + (Scene.LogLogBailout - D) /
      (D - Ln(0.5 * Ln(Orbit.Previous2)) + d1em100);
end;

function TraceABoxPixel(const Scene: TABoxScene; X, Y: Integer; out Hit: TABoxHit): Boolean;
var
  Orbit: TABoxOrbit;
  Ray, P, N: TVec3D;
  I, Steps: Integer;
  AX, AY, Z, DE, LastDE, LastStep, Offset: Double;
  Threshold, Reduction, StepSize: Single;

  function DistanceAt(const V: TVec3D): Double;
  begin
    Result := ABoxDistance(Scene, V, Orbit) * Scene.DEScale;
    if Result < Threshold * s025 then Result := Threshold * s025;
  end;

  procedure Advance(Amount: Double);
  begin
    Z := Z + Amount;
    mAddVecWeight(@Hit.Position, @Ray, Amount);
    Threshold := Scene.DEStop * (1 + Z * Scene.StopFactor);
  end;

  procedure RefineDE;
  var
    J: Integer;
    D: Double;
  begin
    D := -0.5 * LastStep;
    for J := 1 to Scene.RefineSteps do
    begin
      if Abs(DE - Threshold) < s0001 then Break;
      Advance(D);
      if J = Scene.RefineSteps then Break;
      DE := DistanceAt(Hit.Position);
      D := Abs(D) * s055;
      if DE < Threshold then D := -D;
    end;
  end;

  { Calc.RMdoBinSearchIt targets the smooth iteration count when an
    iteration limit, rather than a small DE, stopped the march. }
  procedure RefineIteration;
  var
    J: Integer;
    D, Weight: Double;
    Target, Current, Previous, Slope: Single;
  begin
    Target := Scene.MaxIterations - 0.99;
    D := 0;
    Weight := 1;
    Previous := 0;
    for J := 0 to Scene.RefineSteps do
    begin
      Advance(D);
      Current := SmoothCount(Scene, Hit.Position);
      if (J > 0) and (Abs(Target - Previous) < Abs(Target - Current)) then
      begin
        Advance(-D);
        Current := Previous;
        if D > 0 then Weight := Weight * 0.5 else Weight := Weight * 0.7;
      end;
      Previous := Current;
      if Current > Scene.MaxIterations + 0.9 then D := -3
      else
      begin
        Advance(-0.001);
        Current := SmoothCount(Scene, Hit.Position);
        Slope := Previous - Current;
        if Abs(Slope) < 1e-30 then D := Ord(Previous < Current) - 0.5
        else if Slope < 0 then D := (Target - Current) / (Slope * 500)
        else D := (Target - Current) / (Slope * 1000);
        if D > 4 then D := 2 * Sqrt(D)
        else if D < -9 then D := -3 * Sqrt(-D);
        D := D * Weight + 0.0005;
      end;
    end;
  end;

begin
  Result := False;
  Hit := Default(TABoxHit);
  if (X < 0) or (Y < 0) or (X >= Scene.Width) or (Y >= Scene.Height) then Exit;
  { TMandCalcThread.Execute calls RMCalculateVgradsFOV with X + 1,
    but RMCalculateStartPos with X. }
  AX := (Scene.Width * 0.5 - (X + 1)) * Scene.FOVXmul;
  AY := (Y / Scene.Height - 0.5) * Scene.FOVy;
  BuildViewVectorDFOV(AY, AX, @Ray);
  RotateVectorReverse(@Ray, @Scene.Basis);
  Hit.Direction := NormaliseVectorF(Ray);
  for I := 0 to 2 do
    Hit.Position[I] := Scene.Start[I] + (X * Scene.Basis[0,I] + Y * Scene.Basis[1,I]);
  Z := 0;
  Threshold := Scene.DEStop;
  DE := DistanceAt(Hit.Position);
  if (Orbit.Iterations >= Scene.MaxIterations) or (DE < Threshold) then
    N := MakeVec(0, 0, -1)
  else
  begin
    Reduction := 1;
    Steps := 0;
    repeat
      Inc(Steps);
      if Steps > 65536 then raise ERangeError.Create('Amazing Box ray exceeded the march limit');
      LastDE := DE;
      StepSize := MaxCS(s011, DE * Scene.StepFactor * Reduction);
      LastStep := MinCS(StepSize, MaxCS(Threshold, 0.4) * Scene.StepLimit);
      Advance(LastStep);
      if Z > Scene.EndDepth then Exit;
      DE := Min(DistanceAt(Hit.Position), LastDE + LastStep);
      Reduction := 1;
      if LastDE > DE + s1em30 then
        Reduction := Min(1.0, Max(0.5, LastStep / (LastDE - DE)));
      if Orbit.Iterations >= Scene.MaxIterations then
      begin
        LastStep := 0.5 * LastStep;
        Advance(-LastStep);
        DE := DistanceAt(Hit.Position);
      end;
    until (Orbit.Iterations >= Scene.MinIterations) and
      ((Orbit.Iterations >= Scene.MaxIterations) or (DE < Threshold));
    if Scene.RefineSteps <> 0 then
      if DE < Threshold then RefineDE else RefineIteration;
    { RMCalculateNormals samples in the camera basis. Restore the surface
      orbit after taking the six gradient samples. }
    Offset := Min(1.0, Scene.DEStop) * (1 + Z * Scene.StopFactor) * 0.15;
    for I := 0 to 2 do
    begin
      P := Hit.Position;
      mAddVecWeight(@P, @Scene.Basis[I], Offset);
      N[I] := DistanceAt(P);
      mAddVecWeight(@P, @Scene.Basis[I], -2 * Offset);
      N[I] := N[I] - DistanceAt(P);
    end;
    if SqrLengthOfVec(N) = 0 then N[2] := -1;
    ABoxDistance(Scene, Hit.Position, Orbit);
  end;
  RotateVectorReverse(@N, @Scene.Basis);
  Hit.Normal := NormaliseVectorF(N);
  Hit.Depth := Z * Scene.StepWidth;
  Hit.Iterations := Orbit.Iterations;
  Hit.OrbitTrap := Orbit.OrbitTrap;
  Result := True;
end;

end.
