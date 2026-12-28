program ambient_checks;

{$mode delphi}
{$apptype console}

uses
  Interfaces, Classes, SysUtils, TypeDefinitions, DivUtils, AmbHiQ;

type
  TLinear = class(TAmbHiQCalcR)
    procedure Execute; override;
  end;
  TLinearPano = class(TAmbHiQCalcRpano)
    procedure Execute; override;
  end;
  TQuadratic = class(TAmbHiQCalcRT0)
    procedure Execute; override;
  end;
  TQuadraticPano = class(TAmbHiQCalcRT0pano)
    procedure Execute; override;
  end;

const
  Seed = 148921;
  // Win32 SSE. Bits select the directions that reached a depth sample.
  // Three pixels in each row cover the near edge, interior and far edge.
  Expected: array[0..3, 2..3, 0..2] of Cardinal = (
    (($FFC00007, $FFC003FF, $0007FFE0),
     ($FF800001, $FF80000B, $0001FF80)),
    (($FFC001FF, $FFE001FF, $01FFFFC0),
     ($FF8001FF, $FF8000FF, $01FFFFC0)),
    (($FF800007, $FFE007FF, $001FFF80),
     ($FF000003, $FFE00007, $0000FFA0)),
    (($FF8002FF, $FFF001FF, $06FFFFE0),
     ($FF00037F, $FFC0017F, $03FFFFC0)));

procedure TLinear.Execute;
begin
  RandSeed := Seed;
  inherited;
end;

procedure TLinearPano.Execute;
begin
  RandSeed := Seed;
  inherited;
end;

procedure TQuadratic.Execute;
begin
  RandSeed := Seed;
  inherited;
end;

procedure TQuadraticPano.Execute;
begin
  RandSeed := Seed;
  inherited;
end;

procedure CheckDirections(Mode, Level: Integer);
const
  W = 23;
  H = 17;
var
  Stats: TCalcThreadStats;
  Stop: LongBool;
  Params: TASCparameter;
  Light: array[0..W * H - 1] of TSiLight5;
  Depth: array[0..W * H - 1] of Integer;
  Angles: TAngMaxArrSI;
  Worker: TThread;
  I, D, Points: Integer;
  Bits: Cardinal;
begin
  // Only three pixels are visible. A flat depth field gives exactly zero
  // for every sampled direction. Missed directions keep their sentinel.
  FillChar(Light, SizeOf(Light), 0);
  FillChar(Depth, SizeOf(Depth), 0);
  SetLength(Angles, W * H);
  for I := 0 to High(Light) do
  begin
    if not (I in [1, W + 6]) and (I <> W * H - 2) then Light[I].Zpos := $8000;
    for D := 0 to 31 do Angles[I][D] := -32768;
  end;
  Stop := False;
  Stats := Default(TCalcThreadStats);
  Stats.pLBcalcStop := @Stop;
  Params := Default(TASCparameter);
  with Params do
  begin
    aWidth := W;
    aHeight := H;
    aYstep := 1;
    aYEnd := H - 1;
    aThreadID := 1;
    aATlevelCount := 5;
    aCurrentLevel := Level;
    aZScaleFactor := 22000;
    aZRThreshold := 1;
    aRcount := 1;
    aBorderMirrorSize := 0.125;
    aPsiLight := @Light[0];
    aPCTS := @Stats;
    PATlevel := TPATlevel(@Depth[0]);
    PATmaxArr := @Angles;
  end;
  case Mode of
    0: Worker := TLinear.Create(True);
    1: Worker := TLinearPano.Create(True);
    2: Worker := TQuadratic.Create(True);
    3: Worker := TQuadraticPano.Create(True);
  else
    Halt(2);
  end;
  try
    case Mode of
      0: TLinear(Worker).ASCpar := Params;
      1: TLinearPano(Worker).ASCpar := Params;
      2: TQuadratic(Worker).ASCpar := Params;
      3: TQuadraticPano(Worker).ASCpar := Params;
    end;
    Worker.Start;
    Worker.WaitFor;
    if Assigned(Worker.FatalException) then Halt(3);
  finally
    Worker.Free;
  end;
  Points := 0;
  for I := 0 to High(Light) do
    if Light[I].Zpos < $8000 then
    begin
      Bits := 0;
      for D := 0 to 31 do
        if Angles[I][D] = 0 then Bits := Bits or (Cardinal(1) shl D)
        else if Angles[I][D] <> -32768 then Halt(4);
      if Points > 2 then Halt(5);
      if Bits <> Expected[Mode, Level, Points] then
      begin
        WriteLn('FAIL ambient direction ', Mode, ' ', Level, ' ', Points,
          ' got ', IntToHex(Bits, 8), ' expected ',
          IntToHex(Expected[Mode, Level, Points], 8));
        Halt(1);
      end;
      Inc(Points);
    end;
  if Points <> 3 then Halt(5);
end;

var
  M, L: Integer;
begin
  {$ifdef CPUI386}
  SupportSSE := True;
  {$endif}
  for M := 0 to 3 do
    for L := 2 to 3 do CheckDirections(M, L);
  WriteLn('PASS randomized ambient directions');
end.
