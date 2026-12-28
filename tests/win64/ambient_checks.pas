program ambient_checks;

{$mode delphi}
{$apptype console}

uses
  Interfaces, Classes, SysUtils, TypeDefinitions, DivUtils, AmbHiQ, AmbShadowCalcThreadN;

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

// The last 1..3 columns on i386 leave the four-word loop. Verify the
// individual words against the same rounded vertical averages. The last
// horizontal average is truncated as in the original right-edge loop.
procedure CheckClassicEdges(W: Integer);
const
  H = 17;
var
  Levels: TATlevel;
  Light: TLightPlane;
  Mul: Single;
  Sub, I, A, B, Expected: Integer;

  function Horizontal(X, Y: Integer): Integer;
  var
    K, R: Integer;
  begin
    K := Y * W + X;
    R := Ord(X < W - 1);
    Result := (Levels[1][K] + 1 +
      ((Levels[1][K - 1] + Levels[1][K + R] + R) shr 1)) shr 1;
  end;

begin
  SetLength(Light, W * H);
  for I := 0 to High(Light) do
  begin
    Light[I].Zpos := 1500 + (3 * I + I div W) mod 13;
    Light[I].RoughZposFine := ((I * 83 + 17) and 255) shl 8;
  end;
  if BuildATlevels(PtrInt(@Light[0]), W, H, @Levels, Mul, Sub) <> 2 then
    Halt(6);
  for I := W - 4 to W - 1 do
  begin
    A := Horizontal(I, 0);
    B := Horizontal(I, 1);
    Expected := (A + 1 + ((A + B + 1) shr 1)) shr 1;
    if Levels[2][I] <> Expected then
    begin
      WriteLn('FAIL classic top edge width ', W, ' column ', I,
        ' got ', Levels[2][I], ' expected ', Expected);
      Halt(1);
    end;
  end;
end;

// A group with a saturated sample still contributes to the T0 bins.
// On the original SSE path this pixel is near 9838. The scalar path
// that ignored those samples gave 8788. Leave room for RCPPS variation.
procedure CheckClassicT0;
const
  W = 96;
  H = 72;
var
  Stats: TCalcThreadStats;
  Stop: LongBool;
  Levels: TATlevel;
  Light: TLightPlane;
  P: TASCparameter;
  Worker: TAmbShadowCalcT0;
  X, Y, I: Integer;
begin
  SetLength(Light, W * H);
  for Y := 0 to H - 1 do
    for X := 0 to W - 1 do
    begin
      I := Y * W + X;
      // Crossing ridges, stepped terraces and subpixel depth in byte 7.
      Light[I].Zpos := 1500 + Abs((2 * X + Y) mod 64 - 32)
        + Abs((3 * Y + X) mod 48 - 24) + 10 * ((X div 17 + Y div 11) mod 2);
      Light[I].RoughZposFine := (((29 * X + 61 * Y + 3 * X * Y) and 255) shl 8)
        or ((X + Y) and 127);
      // Include both mixed four-lane groups and entire groups of misses.
      if ((17 * X + 23 * Y) mod 41 = 0) or
         ((X >= 8) and (X < 12) and (Y mod 9 = 5)) then
        Light[I].Zpos := $8000;
    end;
  Light[0].Zpos := 1500;
  Light[1].Zpos := 1566;
  Stop := False;
  Stats := Default(TCalcThreadStats);
  Stats.pLBcalcStop := @Stop;
  P := Default(TASCparameter);
  P.aWidth := W;
  P.aHeight := H;
  P.aYstep := 1;
  P.aYEnd := H - 1;
  P.aThreadID := 1;
  P.aZScaleFactor := 0.25;
  P.aZRThreshold := 0.75;
  P.aPsiLight := @Light[0];
  P.aPCTS := @Stats;
  P.PATlevel := @Levels;
  P.aATlevelCount := BuildATlevels(PtrInt(@Light[0]), W, H, @Levels,
    P.aCorrMul, P.aZsub);
  if P.aATlevelCount <> 2 then Halt(7);
  Worker := TAmbShadowCalcT0.Create(True);
  try
    Worker.ASCpar := P;
    Worker.Start;
    Worker.WaitFor;
    if Assigned(Worker.FatalException) then Halt(8);
  finally
    Worker.Free;
  end;
  I := Light[32 * W + 50].AmbShadow;
  if Abs(I - 9838) > 64 then
  begin
    WriteLn('FAIL classic T0 shading ', I);
    Halt(1);
  end;
end;

var
  M, L: Integer;
begin
  {$ifdef CPUI386}
  SupportSSE := True;
  SupportMMX := True;
  {$endif}
  for M := 0 to 3 do
    for L := 2 to 3 do CheckDirections(M, L);
  WriteLn('PASS randomized ambient directions');
  for M := 96 to 99 do CheckClassicEdges(M);
  CheckClassicT0;
  WriteLn('PASS classic shadow edges and T0');
end.
