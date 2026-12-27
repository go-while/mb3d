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
  Writeln('PASS 22 native stock callbacks, Win32 vectors and file selection');
end.
