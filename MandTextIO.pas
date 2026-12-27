unit MandTextIO;

{$mode delphi}

interface

uses TypeDefinitions, MandHeaderIO;

type
  TMandText = record
    Legacy, HasAddon: Boolean;
    Old: TDiskMandHeader9;
    Disk: TDiskMandHeader10;
    Addon: THeaderCustomAddon;
    Title: AnsiString;
  end;

function EncodeMandText(const Disk: TDiskMandHeader10; const Addon: THeaderCustomAddon;
  const Title: AnsiString): AnsiString;
function TryReadMandText(const Text: AnsiString; var Data: TMandText): Boolean;

implementation

uses SysUtils, MandFileIO;

const
  Alphabet = './0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz';

function EncodeBytes(P: PByte; Count: Integer): AnsiString;
var
  Bits, Groups, I, J: Integer;
begin
  Result := '';
  Groups := (Count + 2) div 3;
  for I := 1 to Groups do
  begin
    Bits := P[0];
    if Count > 1 then Bits := Bits or (Integer(P[1]) shl 8);
    if Count > 2 then Bits := Bits or (Integer(P[2]) shl 16);
    for J := 1 to 4 do
    begin
      Result := Result + Alphabet[(Bits and 63) + 1];
      Bits := Bits shr 6;
    end;
    if (I mod 20) = 0 then Result := Result + #13#10;
    Dec(Count, 3);
    Inc(P, 3);
  end;
end;

function EncodeMandText(const Disk: TDiskMandHeader10; const Addon: THeaderCustomAddon;
  const Title: AnsiString): AnsiString;
var
  A: THeaderCustomAddon;
  I: Integer;
begin
  A := Addon;
  A.bHCAversion := MandAddonVersion;
  A.iFCount := 0;
  if (A.bOptions1 and 3) = 1 then A.iFCount := 2
  else for I := 0 to High(A.Formulas) do
    if A.Formulas[I].iItCount > 0 then A.iFCount := I + 1;
  Result := 'Mandelbulb3Dv18{' + #13#10 + EncodeBytes(@Disk, SizeOf(Disk))
    + EncodeBytes(@A, 8 + A.iFCount * SizeOf(THAformula)) + '}' + #13#10
    + '{Titel: ' + Title + '}' + #13#10;
end;

function TryReadMandText(const Text: AnsiString; var Data: TMandText): Boolean;
var
  T: TMandText;
  Layout: TMandLayout;
  I, J, EndPos, Code, N, Bits, Shift, Count, HeaderSize: Integer;
  Version: Double;
  Bytes: array[0..MandParameterSize + 1] of Byte;

  function AppendChar(C: AnsiChar): Boolean;
  var V: Integer;
  begin
    V := Pos(C, Alphabet) - 1;
    if V < 0 then Exit(False);
    Bits := Bits or (V shl Shift);
    Inc(Shift, 6);
    if Shift = 24 then
    begin
      if Count + 3 > SizeOf(Bytes) then Exit(False);
      Move(Bits, Bytes[Count], 3);
      Inc(Count, 3);
      Shift := 0;
      Bits := 0;
    end;
    Result := True;
  end;

begin
  Result := False;
  I := Pos('{', Text);
  if (I < 1) or (I >= 29) then Exit;
  J := I;
  while (J > 1) and (Text[J - 1] in ['.', '0'..'9']) do Dec(J);
  Version := 14;
  if I > J then
  begin
    Val(Copy(Text, J, I - J), Version, Code);
    if Code <> 0 then Exit;
  end;
  T := Default(TMandText);
  T.Legacy := Version < 16;
  T.HasAddon := Version > 14;
  if T.Legacy then HeaderSize := SizeOf(T.Old) else HeaderSize := SizeOf(T.Disk);
  Bits := 0;
  Shift := 0;
  Count := 0;
  Inc(I);
  while (I <= Length(Text)) and (Text[I] <> '}') do
  begin
    case Text[I] of
      #1..#32: ;
      #133: for J := 1 to 3 do if not AppendChar('.') then Exit;
      else if not AppendChar(Text[I]) then Exit;
    end;
    Inc(I);
  end;
  if (I > Length(Text)) or (Shift <> 0) or (Count < HeaderSize) then Exit;
  if T.Legacy then
  begin
    Move(Bytes, T.Old, HeaderSize);
    if (PLongInt(@Bytes[0])^ < 0) or (PLongInt(@Bytes[0])^ >= 20) then Exit;
  end else begin
    Move(Bytes, T.Disk, HeaderSize);
    if not MandLayout(T.Disk, mfParameters, Layout) then Exit;
  end;
  // Add-on groups start after the header's final (possibly padded) triplet.
  N := ((HeaderSize + 2) div 3) * 3;
  if T.HasAddon then
  begin
    if Count - N < 8 then Exit;
    for J := 0 to High(T.Addon.Formulas) do T.Addon.Formulas[J].iFnr := -1;
    Move(Bytes[N], T.Addon, 8);
    if (T.Addon.iFCount > Length(T.Addon.Formulas)) or
       (not T.Legacy and (T.Addon.bHCAversion <> MandAddonVersion)) then Exit;
    J := 8 + T.Addon.iFCount * SizeOf(THAformula);
    if Count - N <> ((J + 2) div 3) * 3 then Exit;
    Move(Bytes[N], T.Addon, J);
  end else if Count <> N then Exit;
  Inc(I);
  while (I <= Length(Text)) and (Text[I] <> '{') do Inc(I);
  if Copy(Text, I, 8) = '{Titel: ' then
  begin
    Inc(I, 8);
    EndPos := I;
    while (EndPos <= Length(Text)) and (EndPos - I < 48) and
          not (Text[EndPos] in ['}', #10, #13]) do Inc(EndPos);
    T.Title := Copy(Text, I, EndPos - I);
  end;
  Data := T;
  Result := True;
end;

end.
