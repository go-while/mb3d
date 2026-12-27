program MB3DPreview;

{$mode delphi}
{$apptype console}

uses
  Windows, Classes, SysUtils, Math, Math3D, TypeDefinitions,
  MandHeaderIO, MandFileIO, ABoxGeometry;

const
  MaxDimension = 4096;

type
  TBitmapHeader = packed record
    Signature: Word;
    FileSize, Reserved, Offset, InfoSize: Cardinal;
    Width, Height: LongInt;
    Planes, Bits: Word;
    Compression, DataSize, XResolution, YResolution, Colors, Important: Cardinal;
  end;

{ Diagnostic shading. Use the scene's diffuse palette and depth colors with
  one fixed light so geometry can be checked without the GUI paint pipeline. }
function Shade(const Light: TLightingParas9; const Hit: TABoxHit;
  const Key: TVec3D): TRGB;
var
  I, K, A, B: Integer;
  T, S, Ratio: Double;
begin
  S := 0.18 + 0.65 * Max(0.0, DotOfVectors(@Hit.Normal, @Key))
            + 0.17 * Max(0.0, -DotOfVectors(@Hit.Normal, @Hit.Direction));
  T := 32767 / (1 + Sqrt(Hit.OrbitTrap));
  K := 1;
  while (K < High(Light.LCols)) and (T > Light.LCols[K].Position) do Inc(K);
  Ratio := EnsureRange((T - Light.LCols[K-1].Position) /
    Max(1, Integer(Light.LCols[K].Position) - Light.LCols[K-1].Position), 0.0, 1.0);
  for I := 0 to 2 do
  begin
    A := (Light.LCols[K-1].ColorDif shr (8 * I)) and 255;
    B := (Light.LCols[K].ColorDif shr (8 * I)) and 255;
    Result[I] := Round(S * (A + (B - A) * Ratio));
  end;
end;

function Render(Stream: TStream; const Scene: TABoxScene; const Light: TLightingParas9): Integer;
var
  BMP: TBitmapHeader;
  Row: array of Byte;
  Hit: TABoxHit;
  Key: TVec3D;
  RGB: TRGB;
  X, Y, I: Integer;
  T: Double;
begin
  Key := NormaliseVectorF(MakeVec(-0.5, -0.75, -1));
  RotateVectorReverse(@Key, @Scene.Basis);
  Key := NormaliseVectorF(Key);
  SetLength(Row, (Scene.Width * 3 + 3) and (not 3));
  BMP := Default(TBitmapHeader);
  BMP.Signature := $4D42;
  BMP.Offset := SizeOf(BMP);
  BMP.InfoSize := 40;
  BMP.Width := Scene.Width;
  BMP.Height := -Scene.Height; // top-down DIB
  BMP.Planes := 1;
  BMP.Bits := 24;
  BMP.DataSize := Length(Row) * Scene.Height;
  BMP.FileSize := BMP.Offset + BMP.DataSize;
  Stream.WriteBuffer(BMP, SizeOf(BMP));
  Result := 0;
  for Y := 0 to Scene.Height - 1 do
  begin
    T := Y / Max(1, Scene.Height - 1);
    for X := 0 to Scene.Width - 1 do
    begin
      if TraceABoxPixel(Scene, X, Y, Hit) then
      begin
        Inc(Result);
        RGB := Shade(Light, Hit, Key);
      end
      else for I := 0 to 2 do
        RGB[I] := Round((1 - T) * Light.DepthCol[I] + T * Light.DepthCol2[I]);
      for I := 0 to 2 do Row[3 * X + I] := RGB[2 - I];
    end;
    Stream.WriteBuffer(Row[0], Length(Row));
  end;
end;

procedure Execute;
var
  Input: TFileStream;
  Disk: TDiskMandHeader10;
  Addon: THeaderCustomAddon;
  Header: TMandHeader10;
  Scene: TABoxScene;
  Reason, FileName: string;
  W, H, Hits, ID: Integer;
  Handle: THandle;
  Dest: THandleStream;
begin
  if (ParamCount <> 2) and (ParamCount <> 4) then
    raise Exception.Create('Usage: MB3DPreview scene.m3p new.bmp [width height]');
  Input := TFileStream.Create(ParamStr(1), fmOpenRead or fmShareDenyWrite);
  try
    if not ReadMandScene(Input, mfParameters, Disk, Addon) then
    begin
      Input.Position := 0;
      if (Input.Read(ID, SizeOf(ID)) = SizeOf(ID)) and not SupportedMandHeaderID(ID) then
        raise Exception.CreateFmt('Unsupported M3P ID %d. Expected a six-slot scene (IDs 20..44).', [ID]);
      raise Exception.Create('Expected a complete six-slot M3P with add-on version 16');
    end;
  finally
    Input.Free;
  end;
  Header := Default(TMandHeader10);
  if not TryDecodeMandHeader(Disk, Header) then
    raise Exception.Create('Unsupported header');
  W := Header.Width;
  H := Header.Height;
  if ParamCount = 4 then
  begin
    W := StrToInt(ParamStr(3));
    H := StrToInt(ParamStr(4));
  end;
  if (W < 1) or (H < 1) or (W > MaxDimension) or (H > MaxDimension) then
    raise Exception.CreateFmt('Preview dimensions must be in 1..%d', [MaxDimension]);
  if not InitABoxScene(Header, Addon, W, H, Scene, Reason) then
    raise Exception.Create(Reason);
  FileName := ParamStr(2);
  Handle := CreateFile(PChar(FileName), GENERIC_WRITE, 0, nil, CREATE_NEW,
                       FILE_ATTRIBUTE_NORMAL, 0);
  if Handle = INVALID_HANDLE_VALUE then
    raise Exception.CreateFmt('Cannot create %s (%s)', [FileName, SysErrorMessage(GetLastError)]);
  try
    try
      Dest := THandleStream.Create(Handle);
      try
        Hits := Render(Dest, Scene, Header.Light);
      finally
        Dest.Free;
      end;
    finally
      CloseHandle(Handle);
    end;
  except
    SysUtils.DeleteFile(FileName);
    raise;
  end;
  WriteLn('Amazing Box preview ', W, ' x ', H, ', hits ', Hits, ' / ', W * H);
end;

begin
  try
    Execute;
  except
    on E: Exception do
    begin
      WriteLn(StdErr, E.Message);
      Halt(1);
    end;
  end;
end.
