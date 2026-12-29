program difs_checks;

{$mode delphi}
{$apptype console}

{$if defined(CPUI386) or defined(CPU386)}
  {$fatal The i386 dIFS engine requires register callbacks}
{$endif}

uses Interfaces, SysUtils, Math, Math3D, TypeDefinitions, formulas, CustomFormulas, DivUtils, FileHandling, NativeFormulas;

var
  It: TIteration3Dext;
  Samples: array[1..3] of Double;
  Shapes, Transforms, EntryWinner: Integer;

procedure Check(OK: Boolean; const What: string);
begin
  if OK then Exit;
  WriteLn('FAIL ', What);
  Halt(1);
end;

// Sample one full Win32 doHybridIFS3D orbit per formula. The probe starts
// at slot 2 so using the first slot's option buffer would fail.
procedure Surface(const Name: String; Options, Constants, Winner, Count: Integer;
  X, Y, Z, Scale, Color, Distance, Smooth: Double; Transform: Boolean = False);
var
  CF, Sphere: TCustomFormula;
  Tag: array[0..31] of Byte;
  Values: array[0..15] of Double;
  D: Double;

  procedure Near(const Field: String; A, B: Double);
  begin
    Check((A = B) or (IsNan(A) and IsNan(B)) or
      (not IsInfinite(B) and (Abs(A - B) <= 5e-13 * Max(1.0, Abs(B)))),
      Name + '.' + Field);
  end;

begin
  IniCustomF(@CF);
  if Transform then IniCustomF(@Sphere);
  try
    PutStringInCustomF(Tag, Name);
    Check(LoadCustomFormulaFromHeader(Tag, CF, Values), 'load ' + Name);
    Check((CF.pCodePointer <> nil) and not CF.bCPmemReserved and
      (CF.iDEoption = 20 + Ord(Transform)) and (CF.iCFOptionCount = Options) and
      (CF.iConstCount = Constants), 'metadata ' + Name);
    FillCustomVBufWithVars(@CF, Values);
    It := Default(TIteration3Dext);
    It.C1 := 15/64; It.C2 := -1/8; It.C3 := -29/64;
    It.Ju1 := 1/4; It.Ju2 := -3/16; It.Ju3 := 2/8;
    It.DoJulia := True;
    It.iStartFrom := 1; It.iRepeatFrom := 1; It.EndTo := 1;
    It.nHybrid[1] := 1;
    if Transform then
    begin
      // The reference applies the uncounted transform before SphereIFS.
      PutStringInCustomF(Tag, 'SphereIFS');
      Check(LoadCustomFormulaFromHeader(Tag, Sphere, Values), 'load SphereIFS');
      FillCustomVBufWithVars(@Sphere, Values);
      It.EndTo := 2;
      It.nHybrid[1] := Low(Integer) + 1;
      It.nHybrid[2] := 1;
      It.fHybrid[2] := ThybridIteration2(Sphere.pCodePointer);
      It.fHPVar[2] := Sphere.pConstPointer16;
    end;
    It.fHybrid[1] := ThybridIteration2(CF.pCodePointer);
    It.fHPVar[1] := CF.pConstPointer16;
    It.DEoption := 20; It.maxIt := 4; It.bTmp := 2;
    It.RStopD := 0.01; It.Rold := 0.02;
    PInteger(@It.bIsInsideRender)^ := 1;
    D := doHybridIFS3D(@It.C1);
    Check((It.bTmp = Winner) and (It.ItResultI = Count), Name + '.winner');
    Near('x', It.x, X); Near('y', It.y, Y); Near('z', It.z, Z);
    Near('scale', It.VaryScale, Scale); Near('color', It.Dfree1, Color);
    Near('distance', D, Distance); Near('smooth', It.SmoothItD, Smooth);
  finally
    if Transform then FreeCF(@Sphere);
    FreeCF(@CF);
  end;
end;

// FCOM sets carry on an unordered comparison. Both operand orders
// occur in stock formulas, with different consequences for the orbit.
procedure CheckMinimum(const Name: String; X: Double; Index, Mode: Integer;
  Expected: Double);
var
  CF: TCustomFormula;
  Tag: array[0..31] of Byte;
  Values: array[0..15] of Double;
  Apply: ThybridIteration;
begin
  IniCustomF(@CF);
  try
    PutStringInCustomF(Tag, Name);
    Check(LoadCustomFormulaFromHeader(Tag, CF, Values), 'load ' + Name);
    Values[Index] := 0;
    if Mode <> 0 then Values[12] := Mode;
    FillCustomVBufWithVars(@CF, Values);
    It := Default(TIteration3Dext);
    It.x := X;
    It.PVar := CF.pConstPointer16;
    Apply := ThybridIteration(CF.pCodePointer);
    Apply(It.x, It.y, It.z, It.w, @It.C1);
    if IsNaN(Expected) then Check(IsNaN(It.Rout), Name + '.unordered')
    else Check(Abs(It.Rout - Expected) < 1e-12, Name + '.finite');
  finally
    FreeCF(@CF);
  end;
end;

// Force the lookup path with known channel values. Each projection must
// call the correct sampler with the render's own maps and the packed ID.
var
  Maps: TFormulaMaps;
  MapCalls: Integer;
  MapPosition: TVec3D;

function MapSample(Pos: TPVec3D; Number: Integer; Owner: TPFormulaMaps): TVec3D;
begin
  Check((Number = 10) and (Owner = @Maps), 'worker map selection');
  Inc(MapCalls);
  MapPosition := Pos^;
  Result[0] := 0.25;
  Result[1] := 0.5;
  Result[2] := 0.75;
end;

procedure CheckLegacyPlane;
var
  Addon: THeaderCustomAddon;
  CF: TCustomFormula;
  Apply: ThybridIteration;
  ID: Integer;
begin
  Addon := Default(THeaderCustomAddon);
  with Addon.Formulas[0] do
  begin
    iFnr := 8;
    iItCount := 1;
    iOptionCount := 10;
    dOptionValue[2] := 1;
    dOptionValue[3] := 3;
    dOptionValue[4] := 2;
    dOptionValue[5] := 10;
    dOptionValue[6] := 2;
    dOptionValue[7] := -0.125;
    dOptionValue[8] := 2;
    dOptionValue[9] := 1;
    Check(PortableFormulaError(Addon) = '', 'internal plane accepted');
    IniCustomF(@CF);
    try
      ParseCFfromOld(8, @CF, dOptionValue);
      FillCustomVBufWithVars(@CF, dOptionValue);
      Check(NativeFormulaMap(CF, ID) and (ID = 10), 'internal plane map');
      Apply := ThybridIteration(CF.pCodePointer);
      It := Default(TIteration3Dext);
      It.PVar := CF.pConstPointer16;
      It.FormulaMaps := @Maps;
      It.PMapFunc2 := MapSample;
      It.x := 2;
      It.y := -3;
      It.z := 4;
      MapCalls := 0;
      Apply(It.x, It.y, It.z, It.w, @It.C1);
      Check((MapCalls = 1) and (MapPosition[0] = 8) and (MapPosition[1] = 6)
        and (It.Dfree1 = 1.25) and (It.Rout = -1), 'signed X plane projection');
      dOptionValue[2] := 0;
      dOptionValue[1] := 1;
      dOptionValue[9] := 0;
      FillCustomVBufWithVars(@CF, dOptionValue);
      Apply(It.x, It.y, It.z, It.w, @It.C1);
      Check((MapCalls = 2) and (MapPosition[0] = 8) and (MapPosition[1] = 4)
        and (It.Rout = 6), 'absolute Y plane projection');
      // Squaring either normal in Double loses the direction.
      PQWord(@dOptionValue[1])^ := QWord(1023 - 600) shl 52;
      FillCustomVBufWithVars(@CF, dOptionValue);
      Apply(It.x, It.y, It.z, It.w, @It.C1);
      Check((MapCalls = 3) and (MapPosition[0] = 8) and
        (MapPosition[1] = 4 * dOptionValue[1]), 'tiny plane normal');
      PQWord(@dOptionValue[1])^ := QWord(1023 + 600) shl 52;
      FillCustomVBufWithVars(@CF, dOptionValue);
      Apply(It.x, It.y, It.z, It.w, @It.C1);
      Check((MapCalls = 4) and (MapPosition[0] = 8) and
        (MapPosition[1] = 4 * dOptionValue[1]), 'large plane normal');
      dOptionValue[0] := 1;
      dOptionValue[1] := 0;
      dOptionValue[2] := 0.109;
      FillCustomVBufWithVars(@CF, dOptionValue);
      Apply(It.x, It.y, It.z, It.w, @It.C1);
      Check((MapCalls = 5) and (MapPosition[0] = 6),
        'plane basis below the normal threshold');
      dOptionValue[2] := s011;
      FillCustomVBufWithVars(@CF, dOptionValue);
      Apply(It.x, It.y, It.z, It.w, @It.C1);
      Check((MapCalls = 6) and (MapPosition[0] = 6), 'plane at Single threshold');
      dOptionValue[2] := 0.11;
      FillCustomVBufWithVars(@CF, dOptionValue);
      Apply(It.x, It.y, It.z, It.w, @It.C1);
      Check((MapCalls = 7) and (MapPosition[0] > 11.9) and (MapPosition[0] < 12),
        'plane at Double 0.11');
      dOptionValue[0] := 0;
      dOptionValue[2] := 0;
      dOptionValue[1] := 1;
      dOptionValue[6] := 3;
      Check(PortableFormulaError(Addon) <> '', 'invalid plane map channel');
      dOptionValue[5] := 0.25;
      Check(PortableFormulaError(Addon) = '', 'rounded zero ignores plane channel');
      FillCustomVBufWithVars(@CF, dOptionValue);
      Check(not NativeFormulaMap(CF, ID), 'fractional plane map rounds off');
      dOptionValue[6] := 0;
      Check(PortableFormulaError(Addon) = '', 'quarter frame from no map to map 1');
      dOptionValue[5] := 0.75;
      dOptionValue[6] := 2.25;
      Check(PortableFormulaError(Addon) = '', 'rounded plane map and channel');
      FillCustomVBufWithVars(@CF, dOptionValue);
      Check(NativeFormulaMap(CF, ID) and (ID = 1), 'fractional plane map rounds on');
      dOptionValue[6] := 2.75;
      Check(PortableFormulaError(Addon) <> '', 'channel rounds out of range');
      dOptionValue[6] := NaN;
      Check(PortableFormulaError(Addon) <> '', 'invalid plane channel number');
      dOptionValue[6] := 0;
      dOptionValue[5] := 32000.25;
      Check(PortableFormulaError(Addon) = '', 'rounded plane map maximum');
      dOptionValue[5] := 32000.75;
      Check(PortableFormulaError(Addon) <> '', 'plane map above maximum');
      dOptionValue[5] := -0.75;
      Check(PortableFormulaError(Addon) <> '', 'negative plane map');
      dOptionValue[5] := Infinity;
      Check(PortableFormulaError(Addon) <> '', 'invalid plane map number');
      dOptionValue[5] := 0;
      FillCustomVBufWithVars(@CF, dOptionValue);
      Check(not NativeFormulaMap(CF, ID), 'plain plane has no map');
      It.Dfree1 := 0.375;
      Apply(It.x, It.y, It.z, It.w, @It.C1);
      Check((MapCalls = 7) and (It.Dfree1 = 0.375), 'no map preserves trap');
      Addon.bOptions1 := 1;
      Check(PortableFormulaError(Addon) <> '', 'interpolated plane refused');
    finally
      FreeCF(@CF);
    end;
  end;
end;

procedure CheckMap(const Name: String; Sphere: Boolean; Expected: Double);
var
  CF: TCustomFormula;
  Tag: array[0..31] of Byte;
  Values: array[0..15] of Double;
  Apply: ThybridIteration;
  ID: Integer;
begin
  IniCustomF(@CF);
  try
    PutStringInCustomF(Tag, Name);
    Check(LoadCustomFormulaFromHeader(Tag, CF, Values), 'load ' + Name);
    It := Default(TIteration3Dext);
    It.x := 1;
    It.Rold := 4;
    if Name = 'HeightMap2IFS' then
    begin
      Values[3] := 0;
      Values[6] := 0.5;
      It.x := 0.5;
    end
    else
    begin
      Values[7] := 0.5;
      if Name = 'TorusHMVoid' then
      begin
        Values[5] := 0.75;
        Values[6] := 0.25;
      end;
    end;
    FillCustomVBufWithVars(@CF, Values);
    Check(NativeFormulaMap(CF, ID) and (ID = 10), Name + '.map');
    It.PVar := CF.pConstPointer16;
    It.FormulaMaps := @Maps;
    if Sphere then It.PMapFunc := MapSample else It.PMapFunc2 := MapSample;
    MapCalls := 0;
    Apply := ThybridIteration(CF.pCodePointer);
    Apply(It.x, It.y, It.z, It.w, @It.C1);
    Check((MapCalls = 1) and (It.Dfree1 = 0.5), Name + '.trap');
    Check(Abs(It.Rout - Expected) < 1e-12, Name + '.height');
    if Name = 'HeightMap2IFS' then
    begin
      It.x := 0;
      MapCalls := 0;
      It.Dfree1 := 0.375;
      Apply(It.x, It.y, It.z, It.w, @It.C1);
      Check((MapCalls = 0) and (It.Dfree1 = 0.375), Name + '.origin');
      // A tiny finite vector can reach the inverted plane after repeated
      // scaling. The unrounded reciprocal still maps zero Y and Z to zero.
      It.x := 1;
      for ID := 1 to 54 do It.x := It.x / 1024;
      MapCalls := 0;
      Apply(It.x, It.y, It.z, It.w, @It.C1);
      Check((MapCalls = 1) and (It.Dfree1 = 0.5) and (It.Rout = 0),
        Name + '.small coordinate');
      It.x := 0;
      It.z := 1;
      for ID := 1 to 52 do It.z := It.z / 1024;
      MapCalls := 0;
      Apply(It.x, It.y, It.z, It.w, @It.C1);
      Check((MapCalls = 0) and (PQWord(@It.Rout)^ = QWord($8000000000000000)),
        Name + '.negative zero');
    end;
  finally
    FreeCF(@CF);
  end;
end;

procedure CheckHybrids;
var
  Addon: THeaderCustomAddon;

  procedure SetSlot(I: Integer; const Name: string);
  begin
    with Addon.Formulas[I] do
    begin
      iFnr := 20;
      iItCount := 1;
      PutStringInCustomF(CustomFname, Name);
    end;
  end;

begin
  IniDirs[3] := 'M3Formulas';
  Addon := Default(THeaderCustomAddon);
  SetSlot(0, 'FernTransform');
  Check(PortableFormulaError(Addon) <> '', 'uncounted dIFS only');
  SetSlot(1, 'cylinderIFS');
  Check(PortableFormulaError(Addon) = '', 'transform and shape');
  Addon.Formulas[0].iItCount := -1;
  Check(PortableFormulaError(Addon) <> '', 'negative count');
  Addon.Formulas[0].iItCount := 0;
  Check(PortableFormulaError(Addon) = '', 'skip inactive transform');
  Addon.bOptions1 := 1;
  Check(PortableFormulaError(Addon) <> '', 'dIFS interpolation');
  Addon.bOptions1 := 0;
  Addon.Formulas[0].iItCount := 1;
  Addon.Formulas[0].iFnr := 4;
  Check(PortableFormulaError(Addon) <> '', 'mixed orbit');
  Addon.bOptions1 := 2;
  Addon.bOptions3 := 5;
  Check(PortableFormulaError(Addon) = '', 'ordinary then dIFS mix');
  Addon.bOptions3 := 6;
  Check(PortableFormulaError(Addon) <> '', 'obsolete mix after ID 41');
  SetSlot(0, 'SphereIFS');
  Addon.Formulas[1].iFnr := 4;
  Check(PortableFormulaError(Addon, True) = '', 'old dIFS then ordinary mix');
  Addon.bOptions3 := 5;
  Check(PortableFormulaError(Addon) <> '', 'reversed mix');
  Addon.bOptions3 := 0;
  SetSlot(0, 'Menger3');
  SetSlot(1, 'transformIFS');
  Check(PortableFormulaError(Addon) <> '', 'uncounted second part');
  SetSlot(2, 'SphereIFS');
  Check(PortableFormulaError(Addon) = '', 'separate counted parts');
end;

procedure Transform(var X, Y, Z, W: Double; P: Pointer);
begin
  Check((P = @It.C1) and (It.PVar = @Transforms), 'transform slot');
  Check((It.ItResultI = 0) and (Transforms < 2), 'uncounted repeats');
  Inc(Transforms);
  X := X + 1;
  It.VaryScale := It.VaryScale * 2;
  It.Rout := -100;
end;

procedure Shape(var X, Y, Z, W: Double; P: Pointer);
begin
  Check((P = @It.C1) and (It.PVar = @Samples[1]), 'shape slot');
  Check((@X = @It.x) and (@Y = @It.y) and (@Z = @It.z) and (@W = @It.w), 'vector aliases');
  Check(PInteger(@It.SmoothItD)^ = PInteger(@It.bIsInsideRender)^, 'borrowed inside bits');
  Check((It.ItResultI = Shapes) and (Shapes < Length(Samples)), 'count before callback');
  if Shapes = 0 then
    Check((It.bTmp = EntryWinner) and (It.bFirstIt = 0) and (It.OTrap = 65535)
      and (It.Dfree1 = 0) and (It.Dfree2 = 92), 'entry state');
  Inc(Shapes);
  It.Rout := Samples[Shapes];
  It.Dfree1 := 10 + Shapes;
  It.PVar := nil; // The driver must supply it again on a repeated call.
end;

procedure Prepare(Flag: Integer = 0);
begin
  It := Default(TIteration3Dext);
  Shapes := 0;
  Transforms := 0;
  Samples[1] := 8; Samples[2] := 4; Samples[3] := 4;
  It.C1 := 1; It.C2 := 2; It.C3 := 3;
  It.Ju1 := 11; It.Ju2 := 12; It.Ju3 := 13;
  It.x := 21; It.y := 22; It.z := 23; It.w := 24;
  It.J1 := 31; It.J2 := 32; It.J3 := 33; It.J4 := 34;
  It.bTmp := 17; It.bFirstIt := 18; It.ItResultI := 19;
  It.Dfree1 := 91; It.Dfree2 := 92; It.VaryScale := 93;
  It.PVar := @It;
  PInteger(@It.bIsInsideRender)^ := Flag;
  It.RStopD := 9;
  It.maxIt := 3;
  It.iStartFrom := 1;
  It.iRepeatFrom := 3;
  It.EndTo := 4;
  // Neither adjacent hybrid is callable from this range.
  It.nHybrid[0] := 1;
  It.nHybrid[5] := 1;
  It.nHybrid[4] := 2;
  It.fHybrid[4] := Shape;
  It.fHPVar[4] := @Samples[1];
end;

procedure Run(Init: Boolean; Count, Winner: Integer; Distance, Color: Double);
var
  D: Double;
begin
  if Init then EntryWinner := 17 else EntryWinner := 0;
  if Init then D := doHybridIFS3D(@It.C1) else D := doHybridIFS3DnoVecIni(@It.C1);
  if IsNaN(Distance) then Check(IsNaN(D), 'unordered distance')
  else Check(D = Distance, 'minimum distance');
  Check((Shapes = Count) and (It.bTmp = Winner) and (It.ItResultI = Winner)
    and (It.SmoothItD = Winner), 'winner and count');
  Check((It.OTrap = Color) and (It.Dfree2 = Color) and (It.Dfree1 = 10 + Count), 'colors');
  Check((It.PVar = @It) and (It.w = 24) and (It.J4 = 34), 'preserved fields');
  if Init then
  begin
    Check((It.x = 1 + Transforms) and (It.y = 2) and (It.z = 3), 'pixel vector');
    if It.DoJulia then Check((It.J1 = 11) and (It.J2 = 12) and (It.J3 = 13), 'Julia')
    else Check((It.J1 = 1) and (It.J2 = 2) and (It.J3 = 3), 'pixel constants');
  end
  else Check((It.x = 21) and (It.y = 22) and (It.z = 23)
    and (It.J1 = 31) and (It.J2 = 32) and (It.J3 = 33), 'incoming vectors');
end;

procedure InnerShape(var X, Y, Z, W: Double; P: Pointer);
begin
  TPIteration3D(P)^.Rout := X;
end;

procedure NestedFailure(var X, Y, Z, W: Double; P: Pointer);
var
  Inner: TIteration3Dext;
begin
  Inner := Default(TIteration3Dext);
  Inner.x := 7;
  Inner.maxIt := 1;
  Inner.nHybrid[0] := 1;
  Inner.fHybrid[0] := InnerShape;
  Inner.PVar := @Inner;
  Check(doHybridIFS3DnoVecIni(@Inner.C1) = 7, 'nested distance');
  Check((Inner.PVar = @Inner) and (It.PVar = @Samples[1]), 'nested slot restore');
  It.PVar := nil;
  raise Exception.Create('shape failed');
end;

procedure ExpectFailure(Init: Boolean; const Reason: string);
begin
  try
    if Init then doHybridIFS3D(@It.C1) else doHybridIFS3DnoVecIni(@It.C1);
    Check(False, 'expected ' + Reason);
  except
    on E: Exception do
      Check((E.Message = Reason) and (It.PVar = @It), 'cleanup after ' + Reason);
  end;
end;

{$push}
{$asmmode intel}
procedure CheckLargeAngles(const Name: String);
var
  CF: TCustomFormula;
  Tag: array[0..31] of Byte;
  Values: array[0..15] of Double;
  D: Double;
  Before, After: Word;
begin
  IniCustomF(@CF);
  try
    PutStringInCustomF(Tag, Name);
    Check(LoadCustomFormulaFromHeader(Tag, CF, Values), 'load ' + Name);
    FillCustomVBufWithVars(@CF, Values);
    // A real camera sample from the 96 x 72 dIFS comparison. The
    // default scale crosses the x87 angle boundary during this orbit.
    It := Default(TIteration3Dext);
    PQWord(@It.C1)^ := QWord($BFC118B4003D7ED4);
    PQWord(@It.C2)^ := QWord($3FF341271AFB2B08);
    PQWord(@It.C3)^ := QWord($BFF99EE22C4A0CFC);
    It.iStartFrom := 1; It.iRepeatFrom := 1; It.EndTo := 1;
    It.DEoption := 20; It.maxIt := 80;
    It.RStopD := 0.01; It.Rold := 0.01;
    It.fHybrid[1] := ThybridIteration2(CF.pCodePointer);
    It.fHPVar[1] := CF.pConstPointer16;
    It.nHybrid[1] := 15;
    asm
      fnclex
      fnstsw Before
    end;
    D := doHybridIFS3D(@It.C1);
    asm fnstsw After end;
    Check((((Before xor After) and $3800) = 0) and ((After and $40) = 0),
      Name + '.x87 stack');
    Check(not IsNaN(D) and not IsInfinite(D), Name + '.distance');
    if Name = 'wavespIFS' then
      Check((It.ItResultI = 40) and (D < -2000000), Name + '.sine limit')
    else
      Check((It.ItResultI = 1) and (D > 0) and (It.VaryScale > 1e23),
        Name + '.angle limit');
  finally
    FreeCF(@CF);
  end;
end;
{$pop}

procedure CheckWaveHeight;
var
  CF: TCustomFormula;
  Tag: array[0..31] of Byte;
  Values: array[0..15] of Double;
  RunWave: ThybridIteration;
begin
  IniCustomF(@CF);
  try
    PutStringInCustomF(Tag, 'wavespIFS');
    Check(LoadCustomFormulaFromHeader(Tag, CF, Values), 'load wavespIFS');
    // (64^2)^85 = 2^1020. The x87 sine leaves this operand in place.
    // The height exceeds Double until the final division by the scale.
    Values[1] := 64;
    Values[5] := 32;
    Values[6] := 0;
    Values[7] := 85;
    FillCustomVBufWithVars(@CF, Values);
    It := Default(TIteration3Dext);
    It.x := 1;
    It.VaryScale := 1;
    It.PVar := CF.pConstPointer16;
    RunWave := ThybridIteration(CF.pCodePointer);
    RunWave(It.x, It.y, It.z, It.w, @It.C1);
    Check((PQWord(@It.Rout)^ = QWord($FFA0000000000000)) and
      (It.x = 1) and (It.VaryScale = 1), 'wavespIFS unscaled height');
  finally
    FreeCF(@CF);
  end;
end;

procedure CheckSpiral;
var
  Slots: array[0..2] of TCustomFormula;
  Tag: array[0..31] of Byte;
  Values: array[0..15] of Double;
  D: Double;
  I: Integer;

  procedure SetFormula(Index: Integer; const Name: String);
  begin
    PutStringInCustomF(Tag, Name);
    Check(LoadCustomFormulaFromHeader(Tag, Slots[Index], Values), 'load ' + Name);
    if Index = 0 then Values[9] := 1 / 1024;
    FillCustomVBufWithVars(@Slots[Index], Values);
    It.fHybrid[Index] := ThybridIteration2(Slots[Index].pCodePointer);
    It.fHPVar[Index] := Slots[Index].pConstPointer16;
  end;

begin
  It := Default(TIteration3Dext);
  for I := 0 to 2 do IniCustomF(@Slots[I]);
  try
    SetFormula(0, 'transformIFS');
    SetFormula(1, 'transLogSpIFS');
    SetFormula(2, 'SphereIFS');
    It.C1 := 1;
    It.DEoption := 20;
    It.maxIt := 1;
    It.EndTo := 2;
    It.nHybrid[0] := Low(Integer) + 54;
    It.nHybrid[1] := Low(Integer) + 1;
    It.nHybrid[2] := 1;
    // The spiral sees x = 2^-540. Only the intermediate square underflows.
    D := doHybridIFS3D(@It.C1);
    Check((It.ItResultI = 1) and not IsNan(D) and not IsInfinite(D)
      and (Abs(It.x) > 0) and (Abs(It.y) > 0), 'spiral radius');
  finally
    for I := 0 to 2 do FreeCF(@Slots[I]);
  end;
end;

var
  Init: Boolean;
begin
  CheckHybrids;
  CheckLegacyPlane;
  CheckMap('HeightMap2IFS', False, 0.03125);
  CheckMap('SphereHeightMap', True, 0.125);
  CheckMap('SphereHMVoid', True, 0.115);
  CheckMap('CylinderHeightMap', False, 0.125);
  CheckMap('CylinderHMVoid', False, 0.115);
  CheckMap('TorusHMVoid', False, 0.075);
  CheckSpiral;
  CheckLargeAngles('sliceExIFS');
  CheckLargeAngles('gyroidIFS');
  CheckLargeAngles('wavespIFS');
  CheckWaveHeight;
  CheckMinimum('gearIFS', 0, 0, 0, 1.2);
  CheckMinimum('gear2IFS', 0, 0, 0, 0.9);
  CheckMinimum('sliceExIFS', 0, 0, 1, 1);
  CheckMinimum('sliceExIFS', 0, 0, 2, 1);
  CheckMinimum('diniIFS', 1, 0, 0, NaN);
  CheckMinimum('Knots2IFS', 1, 7, 0, NaN);
  {$I surface_checks.inc}
  Surface('transform2IFS', 9, 0, 1, 1,
    48.75, 2.0, -7.25, 16.0, 1.01, 1.296942933498446, 1.0, True);
  Surface('tilingbrickIFS', 9, 0, 1, 1,
    4.75, -2.0, -7.25, 16.0, 1.01, 0.039911016974093605, 1.0, True);
  Surface('Menger1-IFS', 7, 0, 1, 1,
    517.25, 199.25, -1.9999999999999911, 1296.0, 1.01, 0.3667744845445569, 1.0, True);
  Surface('foldingoctIFS', 9, 0, 1, 1,
    27.765671632512458, 30.319425603688728, 4.1607520173712125, 16.0, 1.01, 1.8449890061452732, 1.0, True);
  Surface('trans-qIFS', 8, 0, 3, 3,
    1.62109375, 1.53125, -7.25, 16.0, 1.01, 0.37516406466985075, 3.0, True);
  Surface('PolyFoldEx-symIFS', 10, 4, 4, 4,
    -0.7500000000336717, 1.2499999987316717, -2.000000000763242, 16.0, 1.01, 0.0921796083837069, 4.0, True);
  Surface('Apollo3D-IFS', 10, 4, 1, 1,
    25.279247447527695, 6.822989667763185, -1.8922161690827124, 4.175925338665296, 1.01, 3.112601364269525, 1.0, True);
  Surface('foldinginfyIFS', 9, 0, 3, 3,
    5.25, -2.0, -7.25, 16.0, 1.01, 0.46669050714879645, 3.0, True);
  Surface('tilingbrick2IFS', 9, 0, 4, 4,
    0.75, -2.0, -7.25, 16.0, 1.01, 0.40988176430721796, 4.0, True);
  Surface('PolyFoldIFS', 8, 4, 4, 4,
    -2.958203931310603, 0.6941678624795458, -7.25, 16.0, 1.01, 0.42881257362501407, 4.0, True);
  Surface('transLogSpIFS', 10, 4, 2, 2,
    2.695936428293164, -5.361778250535239, -7.25, 6.595703067751477, 1.01, 0.4873722765690975, 2.0, True);
  Surface('PolyFoldExIFS', 10, 4, 4, 4,
    -0.7500000008867072, -1.2499999986867754, -1.9999999979796534, 16.0, 1.01, 0.09217960825785398, 4.0, True);
  for Init := False to True do
  begin
    Prepare;
    It.fHybrid[4] := NestedFailure;
    ExpectFailure(Init, 'shape failed');
    Prepare;
    It.iRepeatFrom := It.EndTo + 1;
    ExpectFailure(Init, 'Invalid dIFS slot range');
    Prepare;
    It.nHybrid[3] := Low(Integer) + 1;
    It.fHybrid[3] := Transform;
    It.fHPVar[3] := @Transforms;
    It.fHybrid[4] := nil;
    ExpectFailure(Init, 'Missing dIFS callback');
    Prepare;
    It.nHybrid[4] := Low(Integer) + 1;
    It.fHybrid[4] := Transform;
    It.fHPVar[4] := @Transforms;
    ExpectFailure(Init, 'No counted shape in dIFS repeat range');
    Check(Transforms = 2, 'guard at second wrap');

    Prepare(0);
    Run(Init, 1, 1, 8, 11);
    Prepare(-1);
    Run(Init, 3, 2, 4, 12);
    Prepare(1);
    if Init then Run(True, 1, 1, 8, 11) else Run(False, 3, 2, 4, 12);

    Prepare;
    Samples[1] := 65535; Samples[2] := 65536; Samples[3] := 65537;
    It.RStopD := 70000;
    if Init then Run(True, 3, 17, 65535, 92) else Run(False, 3, 0, 65535, 92);
  end;

  // Two uncounted transforms, two shapes, wrap past an empty slot, tie.
  Prepare;
  It.DoJulia := True;
  It.nHybrid[1] := Low(Integer) or 2;
  It.fHybrid[1] := Transform;
  It.fHPVar[1] := @Transforms;
  It.RStopD := 1;
  Run(True, 3, 2, 1, 12);
  Check((Transforms = 2) and (It.VaryScale = 4) and (It.Rout = 4), 'scaled tie');

  Prepare(-1);
  It.maxIt := 0;
  Run(False, 1, 1, 8, 11);
  Prepare;
  Samples[1] := NaN;
  Run(True, 1, 1, NaN, 11);
  Prepare(-1);
  Samples[1] := NaN;
  Run(False, 3, 2, 4, 12);
  Prepare;
  It.RStopD := NaN;
  Run(False, 1, 1, 8, 11);
  // A tie with the stop distance must continue. A later unordered
  // distance wins even after a finite minimum.
  Prepare;
  It.RStopD := Samples[1];
  Samples[2] := NaN;
  Run(True, 2, 2, NaN, 12);
  WriteLn('PASS portable dIFS drivers, pointer bytes=', SizeOf(Pointer));
end.
