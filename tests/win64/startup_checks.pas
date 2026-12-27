program startup_checks;

{$mode delphi}
{$apptype console}

uses Windows, SIMDConstants;

type
  PStorage = ^TSIMDStorage;

procedure Check(OK: Boolean; const What: string);
begin
  if OK then Exit;
  WriteLn('FAIL ', What);
  Halt(1);
end;

procedure TestBlock(P: PByte);
var
  I, Offset: Integer;
  Aligned: PByte;
begin
  FillChar(P^, SizeOf(TSIMDStorage), $a5);
  Aligned := InitSIMDConstants(PStorage(P)^);
  Check((PtrUInt(Aligned) and 15) = 0, 'alignment');
  Check((Aligned >= P + 112) and (Aligned <= P + 127), 'base address');
  Offset := Aligned - P;
  for I := 0 to SizeOf(TSIMDStorage) - 1 do
    if (I < Offset - 8) or (I >= Offset + 216) then
      Check(P[I] = $a5, 'write outside the constants');
  Check(PDouble(Aligned - 8)^ = 0.5, 'smooth');
  Check((PQWord(Aligned)^ = $7FFFFFFFFFFFFFFF) and
        (PQWord(Aligned + 8)^ = $7FFFFFFFFFFFFFFF), 'abs mask');
  Check((PQWord(Aligned + 80)^ = QWord(1) shl 63) and
        (PQWord(Aligned + 88)^ = QWord(1) shl 63), 'sign mask');
  Check(PDouble(Aligned + 208)^ = 70, 'last value');
end;

var
  P: PByte;
  I: Integer;
begin
  {$ifdef CPU64}
  // Exercise an actual high address even if the executable is loaded below 4 GiB.
  for I := 1 to 16 do
  begin
    P := VirtualAlloc(Pointer(PtrUInt(I) shl 32), 4096,
                      MEM_RESERVE or MEM_COMMIT, PAGE_READWRITE);
    if P <> nil then Break;
  end;
  Check(PtrUInt(P) > High(Cardinal), 'allocate above 4 GiB');
  {$else}
  P := VirtualAlloc(nil, 4096, MEM_RESERVE or MEM_COMMIT, PAGE_READWRITE);
  Check(P <> nil, 'allocate page');
  {$endif}
  try
    for I := 0 to 15 do TestBlock(P + I);
    WriteLn('PASS SIMD constants at ', PtrUInt(P), ', all 16 alignments');
  finally
    VirtualFree(P, 0, MEM_RELEASE);
  end;
end.
