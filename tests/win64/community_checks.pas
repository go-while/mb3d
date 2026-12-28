program community_checks;

{$mode delphi}
{$apptype console}
{$ifndef CPU64}{$fatal This check exercises Win64 dispatch only}{$endif}

uses
  Interfaces, Classes, SysUtils, TypeDefinitions, DivUtils, FileHandling,
  CustomFormulas, NativeFormulas, formulas, Calc;

var
  Row: TSearchRec;
  CF: TCustomFormula;
  Tag: array[0..31] of Byte;
  Values: array[0..15] of Double;
  Name, Path: String;
  Body: RawByteString;
  Info: PNativeFormula;
  Count, Total, DE, Expected: Integer;

procedure Require(OK: Boolean; const Expected: String);
begin
  if OK then Exit;
  Writeln('FAIL ', Name, ': ', Expected);
  Halt(1);
end;

{$ifdef MB3D_COMMUNITY}
// One independent Win32 result per native community callback. The other
// files are exercised by the stock checks or generated Pascal adapters.
type
  TSample = record
    Formula: String[32];
    Expected: array[0..3] of Double;
  end;

const
  Samples: array[0..16] of TSample = (
    (Formula: '_AmazingRandom';
     Expected: (1.6858407079646018, -0.8991150442477877, -3.2592920353982304, 8.092035398230088)),
    (Formula: '_Bmod_FernTransform';
     Expected: (1.3516242660321003, 3.2800659043844247, -1.2560058161616325, 1.125)),
    (Formula: '_BPolyCircleTransformV2';
     Expected: (0.234375, -0.1275667550929567, -0.462429487211968, 1.125)),
    (Formula: '_BPolyCircleTransformV2_W';
     Expected: (0.234375, -0.12809280767932796, -0.46433642783756385, 1.125)),
    (Formula: '_BPolygonFromCircleV2';
     Expected: (0.234375, -0.12801813167280887, -0.46406572731393214, 1.125)),
    (Formula: '_BPolygonToCircleV2';
     Expected: (0.234375, -0.12809280767932796, -0.46433642783756385, 1.125)),
    (Formula: '_BSpinBobber_333';
     Expected: (0.234375, -0.0964540604379312, -0.46004769301675225, 1.125)),
    (Formula: '_BSpinBobber_333spintop';
     Expected: (0.234375, -0.0964540604379312, -0.46004769301675225, 1.125)),
    (Formula: '_BT2_Transform2V2';
     Expected: (5.072456690037089, -0.19489311843917442, -0.12827906037717673, 1.125)),
    (Formula: '_BT3_Transform3V2';
     Expected: (3.0286766420634867, -0.20653686523437492, -0.13350596911569, 1.125)),
    (Formula: '_BT4_Transform4V2';
     Expected: (5.857961771884957, -0.15731170054594332, -0.10670493778424125, 1.125)),
    (Formula: '_BTwistBraid_V3v2after';
     Expected: (-0.44062500000000004, -0.1268978542361384, -0.6692732088303086, 1.125)),
    (Formula: '_BTwistBraid_V3v3';
     Expected: (-0.44062500000000004, -0.44232108193161634, -0.4401211619424829, 1.125)),
    (Formula: '_BTwistBraid_V4v0alpha';
     Expected: (-0.44062500000000004, -0.45024476903851973, -0.44800543994508135, 1.125)),
    (Formula: 'MengerIFS_B_2v0';
     Expected: (-0.748305378605437, -1.0169201452481502, 0.5604116833565058, 3.357421875)),
    (Formula: 'Scap';
     Expected: (0.8788239678203591, -0.1581085514290742, 0.18366856198413342, 1.125)),
    (Formula: 'SinAziTwoStage';
     Expected: (0.8738108162926917, -0.1509297029706155, 0.18554179553944783, 1.125)));

var
  Tested: Integer;
  MCT: TMCTparameter;

procedure CheckCoordinates;
var
  I, J: Integer;
  It: TIteration3Dext;
  Callback: ThybridIteration;

  procedure CheckValue(V, Ref: Double; const Axis: String);
  var Tolerance: Double;
  begin
    Tolerance := 5e-13;
    if Abs(Ref) > 1 then Tolerance := Tolerance * Abs(Ref);
    Require(Abs(V - Ref) <= Tolerance, 'Win32 coordinate ' + Axis);
  end;

begin
  for I := Low(Samples) to High(Samples) do
  begin
    if not SameText(Samples[I].Formula, Name) then Continue;
    // Shift the defaults so option order and types also affect the test.
    for J := 0 to CF.iCFOptionCount - 1 do
      case CF.byOptionTypes[J] of
        0,1,13,14,22: Values[J] := Values[J] - (J + 1) / 64;
        2: Values[J] := 1;
        4,5,6: Values[J] := (J * 37 + 11) mod 172 - 86;
        7: Values[J] := 0.25;
      end;
    if SameText(Name, 'MengerIFS_B_2v0') then
    begin
      Values[7] := 1; Values[8] := 2; Values[9] := 1;
      Values[10] := 4; Values[11] := 7; Values[12] := 0.75;
      Values[13] := -0.5; Values[14] := 0;
    end;
    if Pos('_BPOLY', UpperCase(Name)) = 1 then
    begin
      Values[0] := 3;
      Values[1] := -0.75;
    end;
    if Pos('_BTWISTBRAID', UpperCase(Name)) = 1 then
    begin
      Values[5] := 0.75; Values[6] := 20;
      Values[12] := 5; Values[13] := 1.75;
    end;
    FillCustomVBufWithVars(@CF, Values);
    It := Default(TIteration3Dext);
    IniIt3D(@MCT, @It);
    with It do
    begin
      C1 := -11/16; C2 := 5/16; C3 := -3/4;
      J1 := 7/8; J2 := -5/32; J3 := 3/16; J4 := -7/16;
      Ju1 := 1/4; Ju2 := -3/16; Ju3 := 2/8; Ju4 := 7/8;
      x := 15/64; y := -1/8; z := -29/64; w := 9/8;
      PVar := CF.pConstPointer16;
      Rout := Sqr(x) + Sqr(y) + Sqr(z);
      Rold := 1.25; RStopD := 1024; RStop := 1024;
      VaryScale := -13/16; ItResultI := 8; maxIt := 18;
      bFirstIt := 0; bTmp := 2; DoJulia := False;
      Dfree1 := -3/16; Dfree2 := -7/8;
      OTrap := 1.125; DEoption := CF.iDEoption;
      Deriv1 := 3.75; Deriv2 := 1.5; Deriv3 := -0.875;
    end;
    Callback := ThybridIteration(CF.pCodePointer);
    Callback(It.x, It.y, It.z, It.w, @It.C1);
    CheckValue(It.x, Samples[I].Expected[0], 'X');
    CheckValue(It.y, Samples[I].Expected[1], 'Y');
    CheckValue(It.z, Samples[I].Expected[2], 'Z');
    CheckValue(It.w, Samples[I].Expected[3], 'W');
    if SameText(Name, '_BPolyCircleTransformV2_W') then
    begin
      // The Win32 loop crosses exponent boundaries before reaching
      // the active half of this cycle. An exact remainder skips it.
      Values[0] := 3;
      Values[1] := 1;
      Values[2] := 0;
      Values[3] := 0;
      Values[4] := 0.05;
      Values[5] := 0.1;
      Values[6] := 290;
      FillCustomVBufWithVars(@CF, Values);
      It.J4 := 1e-12;
      It.y := 0;
      It.z := 1;
      Callback(It.x, It.y, It.z, It.w, @It.C1);
      CheckValue(It.z, 0.8660254037844386, 'long cycle');
    end;
    Inc(Tested);
    Exit;
  end;
end;
{$endif}

begin
  Count := 0;
  Total := 0;
  // 37 stock Pascal examples and 42 files from the diagnostic branch.
  Expected := 79;
  {$ifdef MB3D_GNJ}Inc(Expected, 8);{$endif}
  {$ifdef MB3D_COMMUNITY}Inc(Expected, 41);{$endif}
  IniDirs[3] := 'M3Formulas-community';
  Require(FindFirst('M3Formulas-community\*.m3f',faAnyFile,Row)=0,'formula directory');
  try
    repeat
      Inc(Total);
      Path := 'M3Formulas-community\' + Row.Name;
      Name := ChangeFileExt(Row.Name,'');

      Info := ReadNativeFormula(Path,Body);
      if Info = nil then
      begin
        {$if defined(MB3D_COMMUNITY) and defined(MB3D_GNJ)}
        Require(SameText(Name, 'murl2_fast'), 'missing supported file');
        {$endif}
        Require(not CanLoadCustomFormula(Path,DE),'unsupported selection');
        Writeln('UNSUPPORTED',#9,Name);
        Continue;
      end;
      Require(not SameText(Name, 'murl2_fast'), 'faulty i386 file accepted');
      Require(NativeFormulaName(Name) and (Length(Body) > 0),'digest');
      Require(CanLoadCustomFormula(Path,DE) and (Info^.DE = DE),'selection');
      IniCustomF(@CF);
      try
        PutStringInCustomF(Tag,Name);
        Require(LoadCustomFormulaFromHeader(Tag,CF,Values),'header');
        Require((CF.pCodePointer <> nil) and (not CF.bCPmemReserved) and
           (CF.iDEoption=DE) and (CF.pConstPointer16 <> nil),'native callback');
        FillCustomVBufWithVars(@CF,Values);
        Writeln('INDEX',#9,Name,#9,Info^.Digest,#9,DE,#9,CF.iCFOptionCount,#9,CF.iConstCount);
        {$ifdef MB3D_COMMUNITY}CheckCoordinates;{$endif}
        Inc(Count);
      finally
        FreeCF(@CF);
      end;
    until FindNext(Row)<>0;
  finally
    FindClose(Row);
  end;

  Name := 'M3Formulas-community';
  Require(Total = 129, 'use the pinned collection of 129 formulas');
  {$ifdef MB3D_COMMUNITY}
  Require(Tested = Length(Samples), 'community coordinate checks');
  {$endif}
  Require(Count = Expected, 'unexpected accepted formula count');
  Writeln('PASS Win64 loader accepted ', Count, ' of ', Total, ' community files');
end.
