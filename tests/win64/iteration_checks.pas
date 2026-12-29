program iteration_checks;

{$mode delphi}
{$apptype console}

uses SysUtils, TypeDefinitions, Math3D, IterationState;

const
  // Synthetic addresses are only compared, never dereferenced.
  {$ifdef CPU64}
  BaseAddress = $210000000;
  {$else}
  BaseAddress = $10000000;
  {$endif}

procedure Check(Condition: Boolean; const What: String);
begin
  if Condition then Exit;
  WriteLn('FAIL ', What);
  Halt(1);
end;

procedure H0(var X, Y, Z, W: Double; P: Pointer); begin X := 10 end;
procedure H1(var X, Y, Z, W: Double; P: Pointer); begin X := 11 end;
procedure H2(var X, Y, Z, W: Double; P: Pointer); begin X := 12 end;
procedure H3(var X, Y, Z, W: Double; P: Pointer); begin X := 13 end;
procedure H4(var X, Y, Z, W: Double; P: Pointer); begin X := 14 end;
procedure H5(var X, Y, Z, W: Double; P: Pointer); begin X := 15 end;

procedure Init0(P: Pointer); begin PInteger(P)^ := 20 end;
procedure Init1(P: Pointer); begin PInteger(P)^ := 21 end;
procedure Init2(P: Pointer); begin PInteger(P)^ := 22 end;
procedure Init3(P: Pointer); begin PInteger(P)^ := 23 end;
procedure Init4(P: Pointer); begin PInteger(P)^ := 24 end;
procedure Init5(P: Pointer); begin PInteger(P)^ := 25 end;

function Sphere(P: TPVec3D; N: Integer{$IFNDEF CPUI386}; Maps: TPFormulaMaps{$ENDIF}): TVec3D;
begin
  Result := P^;
  Result[2] := Result[2] + N;
end;

function XY(P: TPVec3D; N: Integer{$IFNDEF CPUI386}; Maps: TPFormulaMaps{$ENDIF}): TVec3D;
begin
  Result := P^;
  Result[0] := Result[0] - N;
end;

procedure CheckInitialization;
const
  Hybrid: array[0..5] of ThybridIteration2 = (H0, H1, H2, H3, H4, H5);
  Init: array[0..5] of TFormulaInitialization =
    (Init0, Init1, Init2, Init3, Init4, Init5);
var
  M: TMCTparameter;
  It: TIteration3Dext;
  I, J, Pass, Slot, Value: Integer;
  V, Res: TVec3D;
  X, Y, Z, W: Double;
begin
  M := Default(TMCTparameter);
  It := Default(TIteration3Dext);
  Check(PtrUInt(@It.C1) - PtrUInt(@It) = 56, 'formula argument offset');
  Check(PtrUInt(@It.J1) - PtrUInt(@It.C1) = 24, 'Julia offset');
  {$ifdef CPU64}
  Check((SizeOf(It) = 580) and (SizeOf(It.pInitialization) = 48)
    and (PtrUInt(@It.FormulaMaps) - PtrUInt(@It) = 540)
    and (PtrUInt(@It.FormulaXMM) - PtrUInt(@It) = 548)
    and (SizeOf(It.FormulaXMM) = 4 * SizeOf(Double))
    and (PtrUInt(@It.OTrap) - PtrUInt(@It.J1) = 220), 'Win64 iteration layout');
  {$else}
  Check((SizeOf(It) = 456) and (SizeOf(It.pInitialization) = 24)
    and (PtrUInt(@It.OTrap) - PtrUInt(@It.J1) = 168), 'Win32 iteration layout');
  {$endif}
  It.C1 := 91;
  It.C2 := 92;
  It.C3 := 93;
  It.OTrap := 94;
  It.RStopD := 95;
  It.OTrapMode := 96;
  It.bIsInsideRender := True;
  M.dJUx := 1.25;
  M.dJUy := -2.5;
  M.dJUz := 3.75;
  M.dJUw := -4;
  M.pAl16vars := Pointer(BaseAddress + $200);
  M.sPlaceholder := 0.125;
  M.sPlaceholder2 := 0.25;
  M.iPlaceHolder := 37;
  M.iMaxIt := 1234;
  M.dRStop := 1024;
  M.dLNRStop := 10;
  M.bFree := $A5;
  M.wEndTo := 5;
  M.RepeatFrom1 := 3;
  M.StartFrom1 := 2;
  M.RepeatFrom2 := 4;
  M.StartFrom2 := 1;
  for I := 0 to 3 do
    for J := 0 to 3 do M.Smatrix4d[I,J] := 4 * I + J + 0.5;

  for Pass := 0 to 1 do
  begin
    M.bCalcSIT := Pass = 0;
    M.bDoJulia := Pass = 1;
    if Pass = 0 then M.DEoption := 2 else M.DEoption := 20;
    for I := 0 to 5 do
    begin
      Slot := (I + Pass) mod 6;
      M.nHybrid[I] := 31 + Slot;
      M.fHPVar[I] := Pointer(BaseAddress + 16 * Slot);
      M.fHybrid[I] := Hybrid[Slot];
      M.fHln[I] := 0.5 + Slot;
      M.pInitialization[I] := Init[Slot];
    end;
    if Pass = 0 then InitIterationState(@M, @It, Sphere, XY)
                else InitIterationState(@M, @It, XY, Sphere);
    Check(M.pIt3Dext = @It, 'iteration back pointer');
    Check((It.J1 = 1.25) and (It.J2 = -2.5) and (It.J3 = 3.75) and (It.J4 = -4)
      and (It.Ju1 = It.J1) and (It.Ju2 = It.J2) and (It.Ju3 = It.J3)
      and (It.Ju4 = It.J4), 'Julia and saved Julia');
    Check((PtrInt(It.PVar) = BaseAddress + $200) and (It.SmoothItD = 0.125)
      and (It.Rout = 0.25) and (It.ItResultI = 37) and (It.maxIt = 1234)
      and (It.RStop = 1024) and (It.LNRStop = 10), 'iteration parameters');
    Check((It.CalcSIT = (Pass = 0)) and (It.bFree = $A5) and (It.EndTo = 5)
      and (It.DoJulia = (Pass = 1)) and (It.DEoption = M.DEoption)
      and (It.iRepeatFrom = 3) and (It.iStartFrom = 2), 'packed controls');
    Check((It.C1 = 91) and (It.C2 = 92) and (It.C3 = 93) and (It.OTrap = 94)
      and (It.OTrapMode = 96) and It.bIsInsideRender, 'adjacent fields preserved');
    Check(It.Deriv1 = 1, 'initial derivative');
    if Pass = 0 then Check(It.RStopD = 95, 'ordinary distance')
                else Check(It.RStopD = -1e10, 'dIFS distance');
    for I := 0 to 3 do
      for J := 0 to 3 do
        Check(It.SMatrix4[I,J] = 4 * I + J + 0.5, 'rotation matrix');
    for I := 0 to 5 do
    begin
      Slot := (I + Pass) mod 6;
      Check((It.nHybrid[I] = 31 + Slot)
        and (PtrInt(It.fHPVar[I]) = BaseAddress + 16 * Slot)
        and (It.fHln[I] = 0.5 + Slot), 'formula parameters ' + IntToStr(I));
      Check(Assigned(It.fHybrid[I]) and Assigned(It.pInitialization[I]),
        'callback assigned ' + IntToStr(I));
      X := 0;
      Y := 0;
      Z := 0;
      W := 0;
      It.fHybrid[I](X, Y, Z, W, @It.C1);
      Value := 0;
      It.pInitialization[I](@Value);
      Check((X = 10 + Slot) and (Value = 20 + Slot),
        'callback order ' + IntToStr(I));
    end;
    V[0] := 1;
    V[1] := 2;
    V[2] := 3;
    {$IFNDEF CPUI386}
    Check(It.FormulaMaps = @M.FormulaMaps, 'worker map context');
    {$ENDIF}
    Check(Assigned(It.PMapFunc) and Assigned(It.PMapFunc2), 'map callbacks');
    if Pass = 0 then Res := It.PMapFunc(@V, 7{$IFNDEF CPUI386}, It.FormulaMaps{$ENDIF})
                else Res := It.PMapFunc2(@V, 7{$IFNDEF CPUI386}, It.FormulaMaps{$ENDIF});
    Check((Res[0] = 1) and (Res[2] = 10), 'sphere callback');
    if Pass = 0 then Res := It.PMapFunc2(@V, 8{$IFNDEF CPUI386}, It.FormulaMaps{$ENDIF})
                else Res := It.PMapFunc(@V, 8{$IFNDEF CPUI386}, It.FormulaMaps{$ENDIF});
    Check((Res[0] = -7) and (Res[2] = 3), 'XY callback');
  end;
  M.fHybrid[5] := nil;
  M.pInitialization[5] := nil;
  InitIterationState(@M, @It, Sphere, XY);
  Check(not Assigned(It.fHybrid[5]) and not Assigned(It.pInitialization[5]),
    'cleared final slot');
end;

procedure CheckRows;
const
  Stride = 12000 * SizeOf(TsiLight5);
var
  Base, P: TPsiLight5;
  Lights: array[0..5] of TsiLight5;
begin
  Check(SizeOf(TsiLight5) = 18, 'light record size');
  Check(LightRow(@Lights[0], 1, 3 * SizeOf(TsiLight5)) = @Lights[3], 'light row');
  Base := TPsiLight5(BaseAddress);
  Check(LightRow(Base, 0, Stride) = Base, 'first row');
  Check(PtrInt(LightRow(Base, 2, -Stride)) = BaseAddress - 432000, 'negative stride');
  {$ifdef CPU64}
  P := LightRow(Base, 9942, Stride);
  Inc(P, 647);
  Check(PtrInt(P) - BaseAddress = 2147483646, 'record spanning signed boundary');
  Check(PtrInt(LightRow(Base, 9943, Stride)) - BaseAddress = 2147688000,
    'row past signed boundary');
  P := LightRow(Base, 9999, Stride);
  Inc(P, 11999);
  Check(PtrInt(P) - BaseAddress = 2159999982, 'last 12000x10000 record');
  {$endif}
end;

procedure CheckDepth;
var
  M: TMCTparameter;
  L: TsiLight5;
begin
  M := Default(TMCTparameter);
  M.ZcMul := 1;
  M.Zcorr := 1;
  L.NormalZ := -114;
  L.Shadow := $A55A;
  StoreRayDepth(@L, @M, -2, 0);
  Check((L.Zpos = $7FFF) and (L.RoughZposFine = 0), 'negative depth');
  StoreRayDepth(@L, @M, 3, 0.5);
  Check((L.Zpos = $7FFE) and (L.RoughZposFine = $FF80), 'depth and roughness');
  M.ZcMul := 1e20;
  StoreRayDepth(@L, @M, 3, 1);
  Check((L.Zpos = 0) and (L.RoughZposFine = 255), 'far depth saturates');
  Check((L.NormalZ = -114) and (L.Shadow = $A55A), 'adjacent light fields');
end;

{$ifdef WIN64}
procedure CheckMapPrecision;
const
  Width = 7;
  Height = 5;
var
  Map: TLightMap;
  // Offset by one so neither format can rely on aligned loads.
  Data: array[0..Height * (Width + 1) * 6] of Byte;
  Format, Bpp, I, J, C, X, Y, Col, Row, Index, Sample: Integer;
  U, V, Expected: Double;
  XW, YW, Products, Rows: TSVec;
  Factors: array[0..3] of Double;
  Norm: Single;
  Actual: TVec3D;
begin
  Map := Default(TLightMap);
  Map.LMWidth := Width;
  Map.LMHeight := Height;
  Map.iLMstart := PtrInt(@Data[1]);
  for Format := 0 to 1 do
  begin
    Map.iMapType := Format;
    Bpp := 4 + Format * 2;
    if Format = 0 then Norm := s1d255 else Norm := 1 / 65535;
    for Y := 0 to Height - 1 do
      for X := 0 to Width do
        for I := 0 to Bpp - 1 do
          Data[1 + (Y * (Width + 1) + X) * Bpp + I] :=
            (X mod Width * 179 + Y * 113 + I * 71 + 255) and 255;
    for Y := 0 to Height * 4 do
      for X := 0 to Width * 4 do
      begin
        U := X * 0.25;
        V := Y * 0.25;
        Actual := SampleIterationMap(U, V, @Map);
        XW := MakeSplineCoeff(Frac(U));
        YW := MakeSplineCoeff(Frac(V));
        for I := 0 to 3 do
        begin
          XW[I] := XW[I] * Norm;
          Factors[I] := YW[I];
        end;
        for C := 0 to 2 do
        begin
          for J := 0 to 3 do
          begin
            Row := (Y div 4 + J + Height - 1) mod Height;
            for I := 0 to 3 do
            begin
              Col := (X div 4 + I + Width - 1) mod Width;
              Index := 1 + (Row * (Width + 1) + Col) * Bpp;
              if Format = 0 then Sample := Data[Index + 2 - C]
              else
              begin
                Inc(Index, 2 * (2 - C));
                Sample := Data[Index] + 256 * Data[Index + 1];
              end;
              Products[I] := Sample * XW[I];
            end;
            Rows[J] := (Products[0] + Products[2]) + (Products[1] + Products[3]);
          end;
          Expected := Rows[0] * Factors[0] + Rows[1] * Factors[1] +
                      Rows[2] * Factors[2] + Rows[3] * Factors[3];
          Check(Actual[C] = Expected, 'unaligned map filter and wrapped edges');
        end;
      end;
  end;
end;
{$endif}

procedure CheckMap;
var
  Map: TLightMap;
  Pixels: array[0..4,0..5] of Cardinal;
  Words: array[0..4,0..5,0..2] of Word;
  X, Y: Integer;
  V, Seam: TVec3D;
begin
  Map := Default(TLightMap);
  Map.LMWidth := 5;
  Map.LMHeight := 5;
  for Y := 0 to 4 do
    for X := 0 to 5 do
    begin
      Pixels[Y,X] := $FF000080 or ((X mod 5) shl 16) or (Y shl 8);
      Words[Y,X,0] := 128;
      Words[Y,X,1] := 257 * Y;
      Words[Y,X,2] := 257 * (X mod 5);
    end;
  Map.iLMstart := PtrInt(@Pixels[0,0]);
  V := SampleIterationMap(1.5, 2.25, @Map);
  Check((Abs(V[0] * 255 - 1.5) < 1e-5) and (Abs(V[1] * 255 - 2.25) < 1e-5)
    and (Abs(V[2] * 255 - 128) < 1e-4), 'BGR map');
  Map.iMapType := 1;
  Map.iLMstart := PtrInt(@Words[0,0,0]);
  V := SampleIterationMap(1.5, 2.25, @Map);
  Check((Abs(V[0] * 255 - 1.5) < 1e-5) and (Abs(V[1] * 255 - 2.25) < 1e-5)
    and (Abs(V[2] * 65535 - 128) < 1e-4), '48-bit map');
  V := SampleIterationMap(0, 0, @Map);
  Seam := SampleIterationMap(5, 5, @Map);
  Check((Abs(V[0] * 255 - 5 / 6) < 1e-5) and (Abs(V[1] * 255 - 5 / 6) < 1e-5)
    and (Seam[0] = V[0]) and (Seam[1] = V[1]), 'wrapped borders');
end;

begin
  Check(NextRaySeed(High(Integer)) = -2145166650, '32-bit random step');
  CheckInitialization;
  CheckRows;
  CheckDepth;
  CheckMap;
  {$ifdef WIN64}CheckMapPrecision;{$endif}
  WriteLn('PASS iteration callbacks, rows, depth and maps, pointer bytes=', SizeOf(Pointer));
end.
