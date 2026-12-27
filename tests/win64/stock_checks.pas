program stock_checks;

{$mode delphi}
{$apptype console}
{$ifndef CPU64}{$fatal This check exercises Win64 stock dispatch only}{$endif}

uses Interfaces, SysUtils, Classes, Math, TypeDefinitions, DivUtils, FileHandling,
     CustomFormulas;

procedure Check(OK: Boolean; const What: String);
begin
  if OK then Exit;
  Writeln('FAIL ', What);
  Halt(1);
end;

// One step of the original Win32 callback using the installed defaults.
procedure Probe(const Name: String; DE, Options, Constants, First: Integer;
  X, Y, Z, W, J1, J2, J3, Scale: Double);
var
  CF: TCustomFormula;
  It: TIteration3Dext;
  Tag: array[0..31] of Byte;
  Values: array[0..15] of Double;
  Apply: ThybridIteration;

  procedure Near(const Field: String; A, B: Double);
  begin
    Check(not IsNan(A) and not IsInfinite(A) and
      (Abs(A - B) <= 5e-13 * Max(1.0, Abs(B))), Name + '.' + Field);
  end;

begin
  IniCustomF(@CF);
  try
    PutStringInCustomF(Tag, Name);
    Check(LoadCustomFormulaFromHeader(Tag, CF, Values), 'load ' + Name);
    Apply := ThybridIteration(CF.pCodePointer);
    Check(Assigned(Apply) and not CF.bCPmemReserved and
      (CF.iDEoption = DE) and (CF.iCFOptionCount = Options) and
      (CF.iConstCount = Constants), 'metadata ' + Name);
    FillCustomVBufWithVars(@CF, Values);
    It := Default(TIteration3Dext);
    It.C1 := -11/16; It.C2 := 5/16; It.C3 := -3/4;
    It.J1 := 7/8; It.J2 := -5/32; It.J3 := 3/16; It.J4 := -7/16;
    It.Ju1 := 1/4; It.Ju2 := -3/16; It.Ju3 := 2/8; It.Ju4 := 7/8;
    It.x := 15/64; It.y := -1/8; It.z := -29/64; It.w := 9/8;
    It.PVar := CF.pConstPointer16;
    It.Rout := Sqr(It.x) + Sqr(It.y) + Sqr(It.z);
    It.Rold := 1.25; It.RStopD := 1024; It.RStop := 1024;
    It.VaryScale := -13/16; It.ItResultI := 8; It.maxIt := 18;
    It.bTmp := 2; It.Dfree1 := -3/16; It.Dfree2 := -7/8;
    It.OTrap := 1.125; It.DEoption := DE;
    It.Deriv1 := 3.75; It.Deriv2 := 1.5; It.Deriv3 := -0.875;
    Apply(It.x, It.y, It.z, It.w, @It.C1);
    Near('x', It.x, X); Near('y', It.y, Y);
    Near('z', It.z, Z); Near('w', It.w, W);
    Near('J1', It.J1, J1); Near('J2', It.J2, J2); Near('J3', It.J3, J3);
    Near('VaryScale', It.VaryScale, Scale);
    Check(It.bFirstIt = First, Name + '.bFirstIt');
  finally
    FreeCF(@CF);
  end;
end;

// The supplied source example has no Win32 FPC compiler. Compare the
// native assignment to the exponential identity for sinh instead.
procedure CheckSourceExample;
var
  CF: TCustomFormula;
  It: TIteration3Dext;
  Tag: array[0..31] of Byte;
  Values: array[0..15] of Double;
  Apply: ThybridIteration;
  I: Integer;
  A, Expected: Double;
begin
  IniCustomF(@CF);
  try
    PutStringInCustomF(Tag, 'JITTrigExample');
    Check(LoadCustomFormulaFromHeader(Tag, CF, Values), 'source example');
    Apply := ThybridIteration(CF.pCodePointer);
    Check(Assigned(Apply) and not CF.bCPmemReserved and
      (CF.iCFOptionCount = 1) and (Abs(Values[0] - 0.1) < 1e-14), 'scale default');
    for I := -8 to 8 do
    begin
      Values[0] := 0.125 * (I + 1);
      FillCustomVBufWithVars(@CF, Values);
      It := Default(TIteration3Dext);
      It.PVar := CF.pConstPointer16;
      It.x := (I - 3) / 4; It.y := -1; It.z := 2; It.w := 3;
      A := It.x * Values[0];
      Expected := (Exp(A) - Exp(-A)) * 0.5;
      Apply(It.x, It.y, It.z, It.w, @It.C1);
      Check((Abs(It.x - Expected) < 1e-12) and (It.y = -1) and
        (It.z = 2) and (It.w = 3), 'source expression');
    end;
  finally
    FreeCF(@CF);
  end;
end;

procedure CheckOptionRanges;
var
  Addon: THeaderCustomAddon;
  I: Integer;
begin
  Addon := Default(THeaderCustomAddon);
  with Addon.Formulas[0] do
  begin
    iFnr := 20;
    iItCount := 1;
    iOptionCount := 7;
    PutStringInCustomF(CustomFname, 'ABoxVSShapes');
    for I := 0 to 18 do
    begin
      dOptionValue[4] := I;
      Check((PortableFormulaError(Addon) = '') = (I in [1..17]), 'shape range');
    end;
    iOptionCount := 4;
    Check(PortableFormulaError(Addon) = '', 'omitted shape uses default');
    iOptionCount := 5;
    Check(PortableFormulaError(Addon) <> '', 'explicit out-of-range shape');
    PutStringInCustomF(CustomFname, 'TrifoxComplexAngles');
    dOptionValue[0] := 3;
    dOptionValue[3] := 2;
    Check(PortableFormulaError(Addon) = '', 'positive powers');
    dOptionValue[3] := 0;
    Check(PortableFormulaError(Addon) <> '', 'zero angle power');
    iOptionCount := 3;
    Check(PortableFormulaError(Addon) = '', 'omitted angle power');
    dOptionValue[0] := -1;
    Check(PortableFormulaError(Addon) <> '', 'negative radius power');
    iOptionCount := 0;
    Check(PortableFormulaError(Addon) = '', 'both powers omitted');
  end;
end;

procedure CheckFiles;
var
  Addon: THeaderCustomAddon;
  Temp, Folder, FileName, Original, Data: String;
  Stream: TFileStream;
  ID: TGUID;

  procedure WriteFormula(const S: String);
  begin
    Stream := TFileStream.Create(FileName, fmCreate);
    try
      Stream.WriteBuffer(S[1], Length(S));
    finally
      Stream.Free;
    end;
  end;

begin
  Addon := Default(THeaderCustomAddon);
  Addon.Formulas[0].iFnr := 20;
  Addon.Formulas[0].iItCount := 1;
  PutStringInCustomF(Addon.Formulas[0].CustomFname, '_Rotate');
  Check(PortableFormulaError(Addon) <> '', 'transform-only orbit');
  Addon.Formulas[1].iItCount := 1;
  Addon.Formulas[1].iFnr := 4;
  Check(PortableFormulaError(Addon) = '', 'transform then box');
  Addon.bOptions1 := 2;
  Check(PortableFormulaError(Addon) <> '', 'transform-only first hybrid');
  Addon := Default(THeaderCustomAddon);
  Addon.Formulas[0].iFnr := 20;
  Addon.Formulas[0].iItCount := 1;
  PutStringInCustomF(Addon.Formulas[0].CustomFname, 'Menger3');
  Addon.Formulas[0].iOptionCount := -1;
  Check(PortableFormulaError(Addon) <> '', 'negative option count');
  Addon.Formulas[0].iOptionCount := 10;
  Check(PortableFormulaError(Addon) = '', 'installed Menger3');
  Check(not CanLoadF('..\M3Formulas\Menger3'), 'path in formula name');
  Folder := IniDirs[3];
  Stream := TFileStream.Create(Folder + '\Menger3.m3f', fmOpenRead);
  try
    SetLength(Original, Stream.Size);
    Stream.ReadBuffer(Original[1], Length(Original));
  finally
    Stream.Free;
  end;
  Check(CreateGUID(ID) = 0, 'GUID');
  Temp := GUIDToString(ID);
  Check(CreateDir(Temp), 'new scratch folder');
  FileName := Temp + '\Menger3.m3f';
  try
    IniDirs[3] := Temp;
    Check(PortableFormulaError(Addon) <> '', 'missing stock file');
    Data := StringReplace(Original, #13#10, #10, [rfReplaceAll]);
    WriteFormula(StringReplace(Data, #10, #13#10, [rfReplaceAll]));
    Check(PortableFormulaError(Addon) = '', 'CRLF stock');
    WriteFormula(Data);
    Check(PortableFormulaError(Addon) = '', 'LF stock');
    Check(RenameFile(FileName, Temp + '\_Rotate.m3f'), 'rename stock');
    try
      Check(not CanLoadF('_Rotate'), 'other stock body under an allowed name');
    finally
      Check(RenameFile(Temp + '\_Rotate.m3f', FileName), 'restore stock');
    end;
    Data[Pos('[CODE]', Data) + 7] := 'Z';
    WriteFormula(Data);
    Check(PortableFormulaError(Addon) <> '', 'edited machine code');
    WriteFormula(StringOfChar('x', 8193));
    Check(not CanLoadF('Menger3'), 'oversized file');
  finally
    IniDirs[3] := Folder;
    DeleteFile(FileName);
    RemoveDir(Temp);
  end;
end;

begin
  IniDirs[3] := 'M3Formulas';
  CheckFiles;
  Probe('Menger3', 2, 10, 0, 0,
    -0.640625, -1.296875, 0.375, 3.375, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('SierpHilbert', 2, 12, 0, 0,
    -0.640625, -1.296875, -1.625, 3.375, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('MsltoeSym2', 0, 1, 0, 0,
    0.7331270741150443, -0.3566224764933628, -0.1275377165415196, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('Amazing Surf', 11, 8, 0, 1,
    2.121992669533938, -0.4636623898986727, -2.7775494949892163, 6.75, 0.875, -0.15625, 0.1875, 1.5);
  Probe('Amazing Surf 2', 2, 7, 5, 0,
    0.7229809976247031, -0.15625, -4.22105106888361, 10.945368171021377, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('ABoxMod1', 2, 7, 0, 1,
    1.5428650442477876, 1.7811946902654867, 3.4724557522123893, 8.15575221238938, 0.875, -0.15625, 0.1875, 2);
  Probe('ABoxVaryScale2', 11, 6, 0, 1,
    2.75, -1.15625, -3.4375, 9, 0.875, -0.15625, 0.1875, 2);
  Probe('GeneralQuat', 4, 8, 0, 0,
    -0.105224609375, 0.845458984375, 0.25634765625, 0.203125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('ABoxModKali', 2, 5, 4, 0,
    1.9817708333333335, 1.40625, 0.3828125, 4.6875, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_AbsY', -1, 1, 0, 0,
    0.234375, 0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_Rotate', -1, 3, 0, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_RotateC', -1, 3, 0, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_FlipXYc', -1, 1, 0, 0,
    -0.125, 0.234375, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_JuliaSets', -1, 2, 0, 0,
    -0.6875, 0.3125, -0.75, 1.125, 0, 0, 0, -0.8125);
  Probe('_updateC2', -1, 7, 0, 0,
    0.875, -0.125, 0.1875, 1.125, 0.234375, -0.15625, -0.453125, -0.8125);
  Probe('_PartlyJuliaRoff', -1, 4, 1, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.1875, 0.15625, -0.5625, -0.8125);
  Probe('_SphereFolding1', -1, 1, 0, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('ABoxSmoothFold', 11, 8, 1, 1,
    2.5645744991682053, -1.0564298486324102, -3.1430671991988675, 8.101185989333528, 0.875, -0.15625, 0.1875, 2);
  Probe('koch_surf', 2, 14, 2, 0,
    0.09374999989999994, 0.25, -0.13541666659999985, 2.25, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('TgladTetra', 0, 2, 7, 0,
    1.1020073592894148, -0.29654695036131784, 0.11754576166195023, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_Scaling', 2, 1, 0, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_FoldingOct', -1, 0, 0, 0,
    0.453125, 0.234375, 0.125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_addC', -1, 3, 0, 0,
    1.109375, -0.28125, -0.265625, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_AmazingBox', 2, 2, 0, 0,
    1.6991150442477876, -0.9061946902654867, -3.2849557522123893, 8.15575221238938, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_FoldingTetra3d', -1, 2, 0, 0,
    0.453125, 0.234375, 0.125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_helispiral', -1, 8, 1, 0,
    0.23507441341615457, -0.12367967004342648, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_invcylindrical', -1, 0, 0, 0,
    0.232546328256874, -0.02922064063716274, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_ngon', -1, 6, 2, 0,
    -0.234375, 0.4899573262537283, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_PolyFold-sym', -1, 5, 2, 0,
    -0.234375, 0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_PolyFolding', -1, 5, 2, 0,
    -0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_recFold', -1, 5, 2, 0,
    0.234375, -0.125, 2.546875, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_reciprocalX2', -1, 1, 0, 0,
    1.3617021276595744, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_reciprocalX3b', -1, 4, 0, 0,
    0.4998982107379318, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_reciprocalY3b', -1, 4, 0, 0,
    0.234375, -0.26868974643132515, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_RotatedFolding', -1, 4, 0, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_ScaleC4d', 5, 2, 0, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_SinY', -1, 5, 0, 0,
    0.234375, -0.12467473338522769, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_Transform', -1, 8, 0, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.234375, -0.125, -0.453125, -0.8125);
  Probe('_Translate', -1, 3, 0, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_TranslateC4d', -1, 8, 0, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_updateC', -1, 2, 0, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.234375, -0.125, -0.453125, -0.8125);
  Probe('ABoxPlatinumB', 2, 15, 0, 0,
    2.5741150442477876, -1.0624446902654867, -3.0974557522123893, 8.15575221238938, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('ABoxSphereOffset4d', 5, 8, 0, 0,
    1.34375, -0.40625, -0.71875, 1.3125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('ABoxVSShapes', 11, 7, 3, 1,
    1.5058247053306806, -0.49268984284302964, -1.0320944303059825, 3.0279585855872666, 0.875, -0.15625, 0.1875, 2);
  Probe('Aexion1', 4, 1, 0, 1,
    1.2991015625000002, 0.1393359375000002, 2.7428515625000003, -0.2106640624999999, -0.4437500000000001, -0.8187500000000001, -0.1312500000000001, -0.8125);
  Probe('ASurfMod1', 2, 10, 0, 1,
    1.5428650442477876, 1.7811946902654867, -3.0974557522123893, 8.15575221238938, 0.875, -0.15625, 0.1875, 2);
  Probe('ATetraVS', 11, 9, 0, 1,
    1.7883863226668475, -0.6433893720889875, -1.5783798040172183, 4.384253606658721, 0.875, -0.15625, 0.1875, 1.7320508075688772);
  Probe('Benesi3Pow2', 0, 0, 0, 0,
    0.708984375, 0.032922514230734605, 0.07453211505397574, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('CantorIFS', 2, 10, 0, 0,
    -1.296875, -1.625, -0.640625, 3.375, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('DodecahedronIFS', 2, 10, 3, 0,
    0.0002780271230368688, 0.41050013436450555, -0.4992846072414675, 2.9587499999999998, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('genIFS', 2, 10, 0, 0,
    1.55003222823143, 1.2004766039550305, 1.4874516367912294, -1.8, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('IcosahedronIFS', 2, 10, 3, 0,
    0.19400637289060468, -0.18783259744144062, 0.0033559647069932095, 2.25, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('IdesFormula', 0, 5, 0, 0,
    0.8194580078125, -0.12969970703125, 0.3575439453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('KaliLinCombSSE2sm', 0, 1, 1, 1,
    0.44625337565989837, 0.38668182568276616, 0, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('koch_cube', 2, 9, 3, 0,
    -0.640625, -1.296875, 0.375, 3.375, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('koch_oct', 2, 11, 0, 0,
    0.25, 0.46875, -0.09375, 2.25, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('Makin4D p2a', 4, 1, 0, 0,
    1.8844433998962655, 0.8143775933609958, 0.25634765625, 0.203125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('Mandalex', 2, 10, 0, 0,
    2.5741150442477876, -1.0624446902654867, -3.0974557522123893, 8.15575221238938, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('MengerHyper', 2, 11, 0, 0,
    -0.4966196340931335, -1.1981971381830046, 0.5192084024683152, 3.375, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('MengerIFS', 2, 7, 0, 0,
    -0.640625, -1.296875, 0.375, 3.375, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('MengerIFSplus', 2, 10, 0, 0,
    -0.640625, -1.296875, 0.375, 3.375, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('MengerKochV2', 2, 12, 0, 0,
    -0.640625, 0.703125, -0.29166666666665997, 3.375, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('MixPinski4', 6, 11, 0, 0,
    -0.53125, -0.09375, 0.25, 1.75, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('MixPinski4ex', 6, 15, 0, 0,
    -0.53125, -0.09375, 0.25, 1.75, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('OctahedronIFS', 2, 10, 0, 0,
    -0.09375, -0.25, -0.46875, 2.25, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('PseudoXDB', 0, 1, 0, 0,
    1.0091050091911764, -0.3561580882352941, 0.322265625, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('Quadrat3D', 0, 5, 0, 0,
    0.7999229563148789, -0.044333910034602075, 0.42822265625, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('Riemann2', 0, 11, 2, 0,
    0.9242754381628165, -0.16072754934960326, -0.16201054452482874, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('Sierpinski3alt', 2, 10, 0, 0,
    -0.09375, -0.53125, -0.75, 2.25, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('Sierpinski4ex', 6, 15, 0, 0,
    -0.09375, -0.53125, -0.75, 1.25, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('TrifoxComplexAngles', 0, 7, 0, 0,
    1.0356037576411412, -0.0021421949808316217, 0.024508011309095867, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  CheckSourceExample;
  CheckOptionRanges;
  Writeln('PASS 71 stock callbacks, Win32 vectors, options, file selection and source example');
end.
