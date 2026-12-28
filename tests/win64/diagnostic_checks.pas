program diagnostic_checks;

{$mode delphi}
{$apptype console}
{$ifndef CPU64}{$fatal This check exercises Win64 stock dispatch only}{$endif}

uses Interfaces, SysUtils, TypeDefinitions, DivUtils, FileHandling, CustomFormulas,
     NativeFormulas;

var Checked: Integer;

procedure Inspect(const Name: String; DE: Integer);
var
  CF: TCustomFormula;
  Tag: array[0..31] of Byte;
  Values: array[0..15] of Double;
  Map: Integer;
begin
  IniCustomF(@CF);
  try
    PutStringInCustomF(Tag, Name);
    if not LoadCustomFormulaFromHeader(Tag, CF, Values) or
       (CF.pCodePointer = nil) or CF.bCPmemReserved or (CF.iDEoption <> DE) then
      raise Exception.Create('Missing or incompatible original formula ' + Name);
    FillCustomVBufWithVars(@CF, Values);
    if (Name = 'HeightMapLimIFS') and
       (not NativeFormulaMap(CF, Map) or (Map <> 10)) then
      raise Exception.Create('Missing HeightMapLimIFS map 10');
    Inc(Checked);
  finally
    FreeCF(@CF);
  end;
end;

begin
  IniDirs[3] := 'M3Formulas';
  Inspect('_loresmode', -1);
  Inspect('_Simplex3DShift', -1);
  Inspect('ApolloTetraIFS', 21);
  Inspect('BuddhiRotX3', 0);
  Inspect('BuddhiRotX3b', 0);
  Inspect('CosAziTwoStage', 0);
  Inspect('CosAziTwoStageInv', 0);
  Inspect('CosinePow7', 0);
  Inspect('CosSinTwoStage', 0);
  Inspect('CosSinTwoStageInv', 0);
  Inspect('CrossMenger', 2);
  Inspect('diamondIFS', 20);
  Inspect('eiffieCarIFS', 20);
  Inspect('EiffieQ', 4);
  Inspect('HeightMapLimIFS', 20);
  Inspect('invcylIFS', 21);
  Inspect('JosKn-KleinIFS', 20);
  Inspect('JosKn-ModIFS', 20);
  Inspect('K-TowerIFS', 20);
  Inspect('LoHexCIFS', 20);
  Inspect('LoHexIFS', 20);
  Inspect('LoHexTIFS', 20);
  Inspect('LoResCIFS', 20);
  Inspect('LoResIFS', 20);
  Inspect('loresmodeIFS', 21);
  Inspect('LoResTIFS', 20);
  Inspect('MandelCup', 0);
  Inspect('murl', 21);
  Inspect('qh_cubicbulb', 0);
  Inspect('RevCosTwoStage', 0);
  Inspect('RevCosTwoStageInv', 0);
  Inspect('RevSinTwoStage', 0);
  Inspect('RevSinTwoStageInv', 0);
  Inspect('ScherkIFS', 20);
  Inspect('SinAziTwoStageInv', 0);
  Inspect('SinCosTwoStage', 0);
  Inspect('SinCosTwoStageInv', 0);
  Inspect('SinePowSum', 0);
  Inspect('SurfBox', 2);
  Inspect('teapot', 20);
  Inspect('uvc', -1);
  Inspect('yes-Box-two-3finS', 0);
  Inspect('YPicartP8', 0);
  if Checked <> 43 then Halt(1);
  Writeln('PASS 43 optional diagnostic formulas and height map lookup');
end.
