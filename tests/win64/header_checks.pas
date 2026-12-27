program header_checks;

{$mode delphi}
{$apptype console}

uses SysUtils, TypeDefinitions, MandHeaderIO;

const
  FullNames: TMandAuthorBytes = (
    ($41,$E1,$90,$58,$34,$1E,$91, $61,$F1,$98,$5C,$36,$9F,$D1),
    ($61,$F1,$98,$5C,$36,$9F,$D1, $41,$E1,$90,$58,$34,$1E,$91));
  FirstName = 'ABCDEFGHabcdefgh';
  SecondName = 'abcdefghABCDEFGH';

procedure Check(Condition: Boolean; const What: String);
begin
  if Condition then Exit;
  WriteLn('FAIL ', What);
  Halt(1);
end;

procedure CheckLayout;
var
  Disk: TDiskMandHeader10;
  Header: TMandHeader10;
begin
  Check(SizeOf(Disk) = 840, 'disk size');
  Check(PtrUInt(@Disk.sDEcombS) - PtrUInt(@Disk) = 378, 'smooth distance');
  Check(PtrUInt(@Disk.AuthorBytes) - PtrUInt(@Disk) = 382, 'author start');
  Check(PtrUInt(@Disk.AuthorBytes[1][13]) - PtrUInt(@Disk) = 409, 'author end');
  Check(PtrUInt(@Disk.sDOFZsharp2) - PtrUInt(@Disk) = 410, 'second focus');
  Check(PtrUInt(@Disk.sM3dVersion) - PtrUInt(@Disk) = 424, 'version');
  Check(PtrUInt(@Disk.Light) - PtrUInt(@Disk) = 432, 'lighting');
  Check(PtrUInt(@Header.PHCustomF) - PtrUInt(@Header) = 382, 'formula refs');
  Check(PtrUInt(@Header.PCFAddon) - PtrUInt(@Header) = 382 + 6 * SizeOf(Pointer),
    'add-on ref');
  Check(PtrUInt(@Header.sDOFZsharp2) - PtrUInt(@Header) = 382 + 7 * SizeOf(Pointer),
    'runtime second focus');
  Check(PtrUInt(@Header.Light) - PtrUInt(@Header) = 404 + 7 * SizeOf(Pointer),
    'runtime lighting');
end;

procedure CheckNames;
var
  Disk: TDiskMandHeader10;
  Names: AuthorStrings;
  Bytes: TMandAuthorBytes;
begin
  FillChar(Disk, SizeOf(Disk), $FF);
  Disk.MandId := 41;
  Disk.AuthorBytes := FullNames;
  Names := DecodeMandAuthors(Disk);
  Check((Names[0] = FirstName) and (Names[1] = SecondName), 'two full names');
  Names[0] := FirstName + 'X';
  Bytes := PackMandAuthors(Names);
  Check(CompareMem(@Bytes, @FullNames, 28), 'known bytes and truncation');
  Disk.MandId := 40;
  Names := DecodeMandAuthors(Disk);
  Check((Names[0] = '?') and (Names[1] = ''), 'opaque legacy names');

  Disk.MandId := 44;
  Names[0] := 'AB';
  Names[1] := 'Z';
  Disk.AuthorBytes := PackMandAuthors(Names);
  FillChar(Bytes, SizeOf(Bytes), 0);
  Bytes[0][0] := $41;
  Bytes[0][1] := $21;
  Bytes[1][0] := $5A;
  Check(CompareMem(@Disk.AuthorBytes, @Bytes, 28), 'short names and padding');
  Disk.AuthorBytes[0][13] := $FF;
  Names := DecodeMandAuthors(Disk);
  Check((Names[0] = 'AB') and (Names[1] = 'Z'), 'stop at first zero');
  Names[0] := '';
  Names[1] := '';
  Disk.AuthorBytes := PackMandAuthors(Names);
  FillChar(Bytes, SizeOf(Bytes), 0);
  Check(CompareMem(@Disk.AuthorBytes, @Bytes, 28), 'absent bytes');
  Names := DecodeMandAuthors(Disk);
  Check((Names[0] = '?') and (Names[1] = ''), 'absent names');
  Names[1] := 'AB';
  Disk.AuthorBytes := PackMandAuthors(Names);
  Check(Disk.AuthorBytes[0][0] = $3F, 'unknown author marker');
  Names := DecodeMandAuthors(Disk);
  Check((Names[0] = '?') and (Names[1] = 'AB'), 'second author alone');
  Names[0] := 'A!';
  Names[1] := '???';
  Disk.AuthorBytes := PackMandAuthors(Names);
  Names := DecodeMandAuthors(Disk);
  Check((Names[0] = '?') and (Names[1] = ''), 'invalid names');
  Check(ValidMandAuthor('') and ValidMandAuthor('A !') and
    not ValidMandAuthor(FirstName + 'X'), 'valid name rules');
end;

procedure CheckRoundTrip;
const
  {$ifdef CPU64}
  Base = PtrUInt($1234567800001000);
  {$else}
  Base = PtrUInt($12341000);
  {$endif}
var
  I, ID: Integer;
  Raw: array[0..839] of Byte;
  Disk, Original, Written: TDiskMandHeader10;
  Header, Before: TMandHeader10;
  Names: AuthorStrings;
begin
  for I := Low(Raw) to High(Raw) do Raw[I] := (I * 73 + 19) and $FF;
  Move(Raw, Disk, SizeOf(Disk));
  Disk.Width := 720;
  Disk.sDEcombS := 1.5;
  Disk.sDOFZsharp2 := -2.25;
  Disk.Light.VarColZpos := -123;
  FillChar(Header, SizeOf(Header), 0);
  for I := 0 to 5 do Header.PHCustomF[I] := Pointer(Base + PtrUInt(I) * 16);
  Header.PCFAddon := Pointer(Base + 96);
  Before := Header;
  for ID := 20 to 44 do
  begin
    Disk.MandId := ID;
    Original := Disk;
    Check(TryDecodeMandHeader(Disk, Header), 'supported ID');
    Check(CompareMem(@Disk, @Original, 840), 'read leaves disk intact');
    Check((Header.MandId = ID) and (Header.Width = 720) and
      (Header.sDEcombS = 1.5) and (Header.sDOFZsharp2 = -2.25) and
      (Header.Light.VarColZpos = -123), 'decoded scalars');
    for I := 0 to 5 do
      Check(Header.PHCustomF[I] = Before.PHCustomF[I], 'formula ref intact');
    Check(Header.PCFAddon = Before.PCFAddon, 'add-on ref intact');
    FillChar(Written, SizeOf(Written), 0);
    Check(TryEncodeMandHeader(Header, Disk.AuthorBytes, Written), 'encode');
    Check(CompareMem(@Written, @Original, 840), 'all original bytes');
  end;

  Header.Width := 1080;
  Original.Width := 1080;
  Check(TryEncodeMandHeader(Header, Written.AuthorBytes, Written), 'reuse disk');
  Check(CompareMem(@Written, @Original, 840), 'edit keeps opaque bytes');
  Header.MandId := 20;
  Header.sM3dVersion := 1.25;
  Before := Header;
  Names[0] := FirstName;
  Names[1] := SecondName;
  Check(TryBuildMandHeader(Header, Names, 44, 1.75, Written), 'stamped save');
  Original.MandId := 44;
  Original.sM3dVersion := 1.75;
  Original.AuthorBytes := FullNames;
  Check(CompareMem(@Written, @Original, 840), 'only stamps and names changed');
  Check(CompareMem(@Header, @Before, SizeOf(Header)), 'live header intact');
  Check((Names[0] = FirstName) and (Names[1] = SecondName), 'names intact');

  Disk.MandId := 19;
  Check(not TryDecodeMandHeader(Disk, Header), 'reject pre-20');
  Disk.MandId := 45;
  Check(not TryDecodeMandHeader(Disk, Header), 'reject eight slots');
  Check(CompareMem(@Header, @Before, SizeOf(Header)), 'rejected read intact');
  Header.MandId := 45;
  Check(not TryEncodeMandHeader(Header, Disk.AuthorBytes, Written), 'reject ID 45');
  Check(not TryBuildMandHeader(Header, Names, 40, 1, Written), 'reject old stamp');
  Check(not TryBuildMandHeader(Header, Names, 45, 1, Written), 'reject new stamp');
  Check(CompareMem(@Written, @Original, 840), 'rejected write intact');
end;

begin
  CheckLayout;
  CheckNames;
  CheckRoundTrip;
  WriteLn('PASS six-slot headers and authors');
end.
