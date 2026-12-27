program abox_checks;

{$mode delphi}
{$apptype console}

uses Classes, Math3D, TypeDefinitions, MandHeaderIO, MandFileIO, ABoxGeometry;

var
  Header: TMandHeader10;
  Addon: THeaderCustomAddon;
  Scene: TABoxScene;
  Error: string;

procedure Check(Condition: Boolean; const What: string);
begin
  if Condition then Exit;
  WriteLn('FAIL ', What, ' ', Error);
  Halt(1);
end;

procedure LoadParameters;
var
  Disk: TDiskMandHeader10;
  Stream: TFileStream;
begin
  Stream := TFileStream.Create('M3Parameter\ABoxScale2Start.m3p', fmOpenRead);
  try
    Check(ReadMandScene(Stream, mfParameters, Disk, Addon), 'read scene');
  finally
    Stream.Free;
  end;
  Header := Default(TMandHeader10);
  Check(TryDecodeMandHeader(Disk, Header), 'read header');
end;

procedure CheckReference;
var
  X, Y, Count: Integer;
  Hit: TABoxHit;
  ZCorr, ZMul: Double;

  { One-worker Win32 light buffer for the bundled scene. Compare in the
    camera basis and packed depth units. x87 and SSE2 round differently. }
  procedure CheckSample(U, V, Z, NX, NY, NZ: Integer);
  var N: TVec3D;
      I: Integer;
  begin
    Check(TraceABoxPixel(Scene, U, V, Hit), 'reference hit');
    Check(Abs(Round(8388352 - ZMul *
      (Sqrt(Hit.Depth * ZCorr / Scene.StepWidth + 1) - 1)) - Z) <= 1, 'reference depth');
    N := MakeVec(NX, NY, NZ);
    for I := 0 to 2 do
      Check(Abs(Round(DotOfVectors(@Hit.Normal, @Scene.Basis[I]) * 32767 /
        Scene.StepWidth) - N[I]) <= 2, 'reference normal');
  end;

begin
  Check(InitABoxScene(Header, Addon, 128, 128, Scene, Error), 'reference camera');
  ZCorr := Sin(1 / 128);
  ZMul := 8388352 / (Sqrt(Scene.EndDepth * ZCorr + 1) - 0.999999999);
  CheckSample(73, 2, 4456258, -493, -29168, -14922);
  CheckSample(64, 64, 5959571, 5505, 14776, -28724);
  CheckSample(8, 9, 4830358, -29540, -4917, -13301);
  CheckSample(16, 82, 4792530, -20400, 9228, -23924);
  Count := 0;
  for Y := 0 to 127 do for X := 0 to 127 do
    if TraceABoxPixel(Scene, X, Y, Hit) then Inc(Count);
  Check(Count = 11714, 'reference number of hits');
end;

procedure CheckDistance;
var
  Orbit: TABoxOrbit;
  D: Double;
begin
  Check(InitABoxScene(Header, Addon, 200, 200, Scene, Error), 'scene');
  D := ABoxDistance(Scene, MakeVec(0, 0, 0), Orbit);
  Check((D = 0) and (Orbit.Iterations = 60), 'bounded origin');
  { 1028 -> -1024 -> 3072. Equality at the bailout still iterates. }
  D := ABoxDistance(Scene, MakeVec(1028, 0, 0), Orbit);
  Check((D = 768) and (Orbit.Iterations = 2) and (Orbit.OrbitTrap = 1048576), 'escape');
  Scene.MaxIterations := 1;
  D := ABoxDistance(Scene, MakeVec(0.25, 0, 0), Orbit);
  Check((D = 9/32) and (Orbit.OrbitTrap = 1/16), 'inner scale');
  D := ABoxDistance(Scene, MakeVec(0, 0.75, 0), Orbit);
  Check(Abs(D - 123/128) < 1e-12, 'sphere inversion');
  D := ABoxDistance(Scene, MakeVec(0, 3, -4), Orbit);
  Check((D = 0.5) and (Orbit.Radius2 = 1), 'positive and negative box folds');
end;

procedure CheckCamera;
var
  Hit: TABoxHit;
  StartX: Double;
begin
  Check(InitABoxScene(Header, Addon, 200, 200, Scene, Error), 'resized scene');
  Check(Abs(Scene.StepWidth - 2 * Header.dStepWidth) < 1e-12, 'resized step');
  Check(Abs(Scene.DEScale * Scene.StepWidth - 1.7) < 1e-6, 'analytical scale');
  Check(TraceABoxPixel(Scene, 99, 100, Hit), 'principal ray hit');
  Check((Hit.Depth > 0) and (Hit.Depth < Header.dZend - Header.dZstart), 'depth range');
  Check(Abs(SqrLengthOfVec(Hit.Normal) - 1) < 1e-10, 'unit surface normal');
  Check(Abs(Hit.Direction[0] - Header.hVGrads[2,0] / Header.dStepWidth) < 1e-10,
    'direction sampled at x + 1');
  StartX := Header.dXmid + (Header.dZstart - Header.dZmid) * Hit.Direction[0]
    - 2 * Header.hVGrads[0,0];
  Check(Abs(Hit.Position[0] - Hit.Depth * Hit.Direction[0] - StartX) < 1e-9,
    'start plane sampled at x');
  Check(not TraceABoxPixel(Scene, 0, 0, Hit), 'corner miss');
  Header.dZend := Header.dZstart + 0.01;
  Check(InitABoxScene(Header, Addon, 200, 200, Scene, Error), 'short depth range');
  Check(not TraceABoxPixel(Scene, 99, 100, Hit), 'far plane clipping');
end;

procedure CheckVersionDefaults;
var
  Old: TMandHeader10;
  Saved: THeaderCustomAddon;
  Hit: TABoxHit;
  I: Integer;
begin
  Old := Header;
  Old.MandId := 22;
  Old.dFOVy := 0;
  Old.dXmid := 0;
  Old.dYmid := 0;
  Old.dZmid := 0;
  Old.dZstart := -10;
  Old.dZend := 10;
  Old.dZoom := 100;
  Old.RStop := 2;
  Old.sDEstop := 0.4;
  Old.bVaryDEstopOnFOV := 0;
  Old.mZstepDiv := 0.5;
  Old.sRaystepLimiter := 0;
  FillChar(Old.hVGrads, SizeOf(Old.hVGrads), 0);
  for I := 0 to 2 do Old.hVGrads[I,I] := 1;
  Saved := Addon;
  Check(InitABoxScene(Old, Saved, 128, 128, Scene, Error), 'ID 22 camera');
  Check((Scene.StepLimit > 45) and (Scene.StepLimit < 46), 'ID 22 step limit');
  Check(TraceABoxPixel(Scene, 64, 64, Hit), 'ID 22 center ray');
  Check(Old.sRaystepLimiter = 0, 'preserve stored limiter');
  Old.MandId := 20;
  Old.mZstepDiv := 0;
  Old.bPlanarOptic := 1;
  Old.bNewOptions := 1;
  Old.iOptions := 6;
  Old.TilingOptions := 17;
  Saved.bHybOpt1 := $11;
  Check(InitABoxScene(Old, Saved, 128, 128, Scene, Error) and
    (Scene.StepFactor = s03), 'ignore unused ID 20 options');
end;

begin
  LoadParameters;
  CheckVersionDefaults;
  CheckReference;
  CheckDistance;
  CheckCamera;
  LoadParameters;
  Addon.iFCount := 0;
  Check(InitABoxScene(Header, Addon, 200, 200, Scene, Error), 'text count is optional');
  Header.MandId := 44;
  Addon.bHybOpt1 := $11;
  Check(not InitABoxScene(Header, Addon, 200, 200, Scene, Error), 'hybrid range');
  Addon.bHybOpt1 := 0;
  Addon.Formulas[1].iItCount := 1;
  Check(not InitABoxScene(Header, Addon, 200, 200, Scene, Error), 'hybrid');
  Addon.Formulas[1].iItCount := 0;
  Addon.bOptions2 := 1;
  Check(not InitABoxScene(Header, Addon, 200, 200, Scene, Error), 'disabled analytical DE');
  Addon.bOptions2 := 0;
  Addon.Formulas[0].iFnr := 20;
  Check(not InitABoxScene(Header, Addon, 200, 200, Scene, Error), 'external formula');
  Addon.Formulas[0].iFnr := 4;
  Header.bIsJulia := 1;
  Check(not InitABoxScene(Header, Addon, 200, 200, Scene, Error), 'Julia');
  WriteLn('PASS Amazing Box geometry');
end.
