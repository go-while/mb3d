(*
  HeightMapGenerator for MB3D
  Copyright (C) 2016-2019 Andreas Maschke

  This is free software; you can redistribute it and/or modify it under the terms of the GNU Lesser
  General Public License as published by the Free Software Foundation; either version 2.1 of the
  License, or (at your option) any later version.

  This software is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without
  even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
  Lesser General Public License for more details.
  You should have received a copy of the GNU Lesser General Public License along with this software;
  if not, write to the Free Software Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA
  02110-1301 USA, or see the FSF site: http://www.fsf.org.
*)
unit PNMReader;

{$mode delphi}

interface

uses
  SysUtils, Classes, Windows;

type
  TPGM16Reader = class
  private
    FBuffer: PWord;
    FWidth, FHeight: Integer;
    FMapMaxValue: Integer;
    procedure LoadBinary(Stream: TStream);
    procedure LoadText(Stream: TStream);
  public
    constructor Create;
    destructor Destroy; override;
    procedure LoadFromFile( const Filename: String);
    property Width: Integer read FWidth;
    property Height: Integer read FHeight;
    property Buffer: PWord read FBuffer;
    property MapMaxValue: Integer read FMapMaxValue;
  end;

implementation

constructor TPGM16Reader.Create;
begin
  inherited;
  FBuffer := nil;
end;

destructor TPGM16Reader.Destroy;
begin
  if FBuffer <> nil then
    FreeMem( FBuffer );
  inherited;
end;

// A raw PGM carries the same sample values as the text maps written by
// MB3D. Preserve those values, including zeros and the first raster byte.
procedure TPGM16Reader.LoadBinary(Stream: TStream);
var
  C: AnsiChar;
  W, H, MaxValue, BytesPerPixel, X, Y, Sample: Integer;
  RasterBytes: Int64;
  Row: array of Byte;
  Data, Dest: PWord;

  procedure NextHeaderChar;
  begin
    Stream.ReadBuffer(C, 1);
    // A comment can follow a number directly. Its CR or LF still counts
    // as white space, including the final separator before the raster.
    if C = '#' then
      repeat Stream.ReadBuffer(C, 1) until C in [#10, #13];
  end;

  function Number: Integer;
  var
    Digit: Integer;
  begin
    while C in [#9..#13, ' '] do NextHeaderChar;
    if not (C in ['0'..'9']) then raise Exception.Create('Invalid PGM header');
    Result := 0;
    repeat
      Digit := Ord(C) - Ord('0');
      if Result > (High(Integer) - Digit) div 10 then
        raise Exception.Create('PGM number out of range');
      Result := Result * 10 + Digit;
      NextHeaderChar;
    until not (C in ['0'..'9']);
    if not (C in [#9..#13, ' ']) or (Result < 1) then
      raise Exception.Create('Invalid PGM header');
  end;

begin
  NextHeaderChar;
  if not (C in [#9..#13, ' ']) then raise Exception.Create('Invalid PGM signature');
  W := Number;
  H := Number;
  MaxValue := Number;
  if MaxValue > High(Word) then raise Exception.Create('Invalid PGM depth');
  // LoadLightMap includes a wrap column and row, with six bytes per pixel.
  if (Int64(W) + 1) * (Int64(H) + 1) > (High(Integer) - 6) div 6 then
    raise Exception.Create('PGM exceeds the light map size limit');
  BytesPerPixel := 1 + Ord(MaxValue > 255);
  RasterBytes := Int64(W) * H * BytesPerPixel;
  // Accept a Windows line break only if the extra byte precedes a full
  // single raster. Blindly skipping whitespace here loses real samples.
  if (C = #13) and (Stream.Size - Stream.Position = RasterBytes + 1) then
  begin
    Stream.ReadBuffer(C, 1);
    if C <> #10 then raise Exception.Create('Invalid PGM line break');
  end;
  if Stream.Size - Stream.Position <> RasterBytes then
    raise Exception.Create('Expected one complete PGM raster');
  SetLength(Row, W * BytesPerPixel);
  GetMem(Data, W * H * SizeOf(Word));
  try
    Dest := Data;
    for Y := 0 to H - 1 do
    begin
      Stream.ReadBuffer(Row[0], Length(Row));
      for X := 0 to W - 1 do
      begin
        if BytesPerPixel = 1 then Sample := Row[X]
        else Sample := (Integer(Row[2 * X]) shl 8) or Row[2 * X + 1];
        if Sample > MaxValue then raise Exception.Create('Invalid PGM sample');
        Dest^ := Sample;
        Inc(Dest);
      end;
    end;
    if Assigned(FBuffer) then FreeMem(FBuffer);
    FBuffer := Data;
    Data := nil;
    FWidth := W;
    FHeight := H;
    FMapMaxValue := MaxValue;
  finally
    if Assigned(Data) then FreeMem(Data);
  end;
end;

procedure TPGM16Reader.LoadFromFile( const Filename: String);
var
  Stream: TFileStream;
  Magic: array[0..1] of AnsiChar;
begin
  Stream := TFileStream.Create(Filename, fmOpenRead or fmShareDenyWrite);
  try
    Stream.ReadBuffer(Magic, 2);
    if (Magic[0] = 'P') and (Magic[1] = '5') then LoadBinary(Stream)
    else
    begin
      Stream.Position := 0;
      LoadText(Stream);
    end;
  finally
    Stream.Free;
  end;
end;

procedure TPGM16Reader.LoadText(Stream: TStream);
var
  Lines: TStringList;
  Line: String;
  MaxValue: Integer;
  I, J, LineIdx: Integer;
  Lst: TStringList;
  CurrPGMBuffer: PWord;
begin
  Lines := TStringList.Create;
  try
    Lines.LoadFromStream(Stream);
    LineIdx := 0;
    Line := Trim( Lines[LineIdx] ); Inc(LineIdx);
    if Line <> 'P2' then
      raise Exception.Create('Unexpected Header <'+Line+'>');
    Line := Trim( Lines[LineIdx] ); Inc(LineIdx);
    if ( Length(Line) > 0 ) and ( Line[1] = '#' ) then begin // ignore comment
      Line := Trim( Lines[LineIdx] ); Inc(LineIdx);
    end;
     Lst := TStringList.Create;
     try
       I := Pos(' ', Line );
       FWidth := StrToInt( Copy( Line, 1, I - 1 ) );
       FHeight := StrToInt( Copy( Line, I + 1, Length(Line) - I ) );
       if ( FWidth < 1 ) or ( FHeight < 1 ) then
         raise Exception.Create('Invalid Size <'+Line+'>');
       MaxValue := StrToInt( Trim( Lines[LineIdx] ) ); Inc(LineIdx);
       if MaxValue < 1 then
         raise Exception.Create('Invalid Depth <'+IntToStr(MaxValue)+'>');
       if Assigned(FBuffer) then FreeMem(FBuffer);
       FBuffer := nil;
       GetMem( FBuffer, FWidth * FHeight * SizeOf( Word ) );
       Lst.Delimiter := ' ';
       CurrPGMBuffer := FBuffer;
       FMapMaxValue := High(Word); // Preserve the legacy P2 map scale.
       for I:=0 to FHeight - 1 do begin
         Lst.DelimitedText := Trim( Lines[LineIdx] ); Inc(LineIdx);
         if Lst.Count <> FWidth then
           raise Exception.Create('Invalid Line <'+IntToStr(I)+'>: Found <'+IntToStr(Lst.Count)+' items, expected <'+IntToStr(FWidth));
          for J := 0 to Width - 1 do begin
            CurrPGMBuffer^ := Word( StrToInt( Lst[J] ) );
            Inc( CurrPGMBuffer );
          end;
       end;
     finally
       Lst.Free;
     end;
  finally
    Lines.Free;
  end;
end;

end.
