program legacy_checks;

{$mode delphi}
{$apptype console}

{ Run from the source root with the bundled M3Formulas. No callback is invoked. }
uses Interfaces, SysUtils, TypeDefinitions, DivUtils, CustomFormulas,
     FileHandling, HeaderTrafos;

procedure Probe(ID, Selector, Slot: Integer; const Name: string;
  LoadNow: Boolean; const Expected: array of Double);
var
  H: TMandHeader8;
  A: THeaderCustomAddon;
  CF: TCustomFormula;
  J, ConvertedCount: Integer;

  procedure ReportFailure(const Reason: string);
  begin
    WriteLn('FAIL ID=', ID, ' selector=', Selector, ' slot=', Slot,
      ' name=', Name, ' LoadFs=', LoadNow, ' ', Reason);
    ExitCode := 1;
  end;

begin
  if not FileExists('M3Formulas\' + Name + '.m3f') then
  begin
    ReportFailure('missing stock file');
    Exit;
  end;
  H := Default(TMandHeader8);
  A := Default(THeaderCustomAddon);
  CF := Default(TCustomFormula);
  IniCustomF(@CF);
  try
    H.MandId := ID;
    H.Width := 32;
    H.Height := 24;
    H.dZoom := 1;
    H.iOptions := Selector;
    H.dPow := 6.25;
    H.dCustomOption1 := 3.5;
    H.dZmul := 0;
    H.dMinR := 0.25;
    H.PCFAddon := @A;
    if LoadNow then H.PHCustomF[Slot] := @CF;
    if ID in [10..15] then PutStringInCustomF(H.CustomFname, Name);
    if Selector = 9 then
    begin
      H.iHcount[0] := 1;
      H.iHcount[Slot] := 2;
      H.iHformula[Slot] := 8;
      H.iHformula[2] := 8;  { Inactive external slot. }
    end;
    if ID = 16 then  { Old separate add-on without an option count. }
    begin
      A.bHCAversion := 1;
      A.Formulas[Slot].iFnr := 20;
      A.Formulas[Slot].iItCount := 1;
      PutStringInCustomF(A.Formulas[Slot].CustomFname, Name);
      A.Formulas[Slot].dOptionValue[0] := 3.5;
      A.Formulas[Slot].dOptionValue[1] := 1;
    end;
    if not ConvertHeaderFromOldParas(H, LoadNow) then
    begin
      ReportFailure('conversion failed');
      Exit;
    end;
    if A.bHCAversion <> 1 then ReportFailure('changed legacy add-on version');
    ConvertedCount := Length(Expected);
    if ID = 16 then ConvertedCount := 0
    else if (ID >= 10) and not LoadNow then ConvertedCount := 3;
    if A.Formulas[Slot].iOptionCount <> ConvertedCount then
      ReportFailure('unexpected count before initialization');
    if (Selector = 9) and (A.Formulas[2].iOptionCount <> 0) then
      ReportFailure('inferred options for inactive slot');
    UpdateFormulaOptionTo20(@A);
    ParseExternFormulas(@A);
    Ini1CFfromHAddon(@A, @CF, Slot);
    with A.Formulas[Slot] do
    begin
      if (iFnr <> 20) or (iItCount <= 0) or not SameText(CustomFtoStr(CustomFname), Name)
        or (iOptionCount <> Length(Expected)) or (CF.iCFOptionCount <> Length(Expected))
        then ReportFailure('wrong formula or option count');
      for J := 0 to High(Expected) do
        if dOptionValue[J] <> Expected[J] then
          ReportFailure(Format('option %d expected %g got %g', [J, Expected[J], dOptionValue[J]]));
    end;
  finally
    FreeCF(@CF);
  end;
end;

var LoadNow: Boolean;
begin
  IniDirs[3] := 'M3Formulas';
  for LoadNow := False to True do
  begin
    Probe(6, 12, 0, 'Fuzzy', LoadNow, [6.25, 1]);
    Probe(6, 12 or (1 shl 18), 0, 'Fuzzy', LoadNow, [6.25, -1]);
    Probe(6, 11, 0, 'Riemann', LoadNow, [6.25]);
    { ID 12 uses dPow. From ID 13 the first option has its own field.
      Quadrat3D's last two options must come from the stock file. }
    Probe(12, 11, 0, 'Quadrat3D', LoadNow, [6.25, 0, 0.25, 0, 1]);
    Probe(13, 11, 0, 'Riemann', LoadNow, [3.5]);
    Probe(15, 9, 1, 'Quadrat3D', LoadNow, [3.5, 0, 0.25, 0, 1]);
  end;
  Probe(16, 11, 0, 'Fuzzy', False, [8, -1]);
  if ExitCode = 0 then WriteLn('PASS legacy options');
end.
