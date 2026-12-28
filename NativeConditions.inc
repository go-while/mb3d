// The sign bit marks an uncounted transform. Each callback updates the
// live repeat counts, leaving the current slot's remaining visits intact.
procedure SetHybridCount(It: TPIteration3D; Slot, Count: Integer); inline;
var N: Integer;
begin
  N := EnsureRange(Slot, 1, 6) - 1;
  It^.nHybrid[N] := (It^.nHybrid[N] and Low(Integer)) or Count;
end;

procedure NativeCondItcountR(var x, y, z, w: Double; It: TPIteration3D);
var P: Pointer;
    Offset: Integer;
begin
  P := It^.PVar;
  // Both DSQUARE options already contain squared radii. Equality takes
  // the lower branch, as it does for the supplied x87 comparisons.
  Offset := 32;
  if It^.Rout > OptionD(P, 16) then
    if It^.Rout > OptionD(P, 24) then Offset := 40 else Offset := 36;
  SetHybridCount(It, OptionI(P, 28), EnsureRange(OptionI(P, Offset), 0, 99999));
end;

procedure SwitchVisits(It: TPIteration3D; P: Pointer);
var Threshold, Offset: Integer;
begin
  Threshold := EnsureRange(OptionI(P, 12), 1, 100);
  if It^.bFirstIt < Threshold then Offset := 20
  else if It^.bFirstIt = Threshold then Offset := 24
  else Offset := 28;
  SetHybridCount(It, OptionI(P, 16), EnsureRange(OptionI(P, Offset), 0, 100));
end;

procedure NativeCondItcountSwitch(var x, y, z, w: Double; It: TPIteration3D);
begin
  Inc(It^.bFirstIt);
  SwitchVisits(It, It^.PVar);
end;

procedure NativeCondItcountSwX2(var x, y, z, w: Double; It: TPIteration3D);
begin
  Inc(It^.bFirstIt);
  SwitchVisits(It, It^.PVar);
  SwitchVisits(It, PByte(It^.PVar) - 20);
end;

procedure LyapunovVisits(It: TPIteration3D; Lo, Hi: Integer);
var
  P: Pointer;
  A, B, Shift: Integer;
begin
  P := It^.PVar;
  Inc(It^.bFirstIt);
  // The original decrements the low nibble before testing it. Visits
  // 16 and 17 both select bit zero. When A = B the high write wins.
  Shift := Max(0, (It^.bFirstIt and 15) - 1);
  A := OptionI(P, 16);
  B := OptionI(P, 20);
  if (OptionI(P, 12) and (1 shl Shift)) <> 0 then
  begin
    SetHybridCount(It, B, Lo);
    SetHybridCount(It, A, Hi);
  end
  else
  begin
    SetHybridCount(It, A, Lo);
    SetHybridCount(It, B, Hi);
  end;
end;

procedure NativeCondLyapunov(var x, y, z, w: Double; It: TPIteration3D);
begin
  LyapunovVisits(It, 0, 1);
end;

procedure NativeCondLyapunovEx(var x, y, z, w: Double; It: TPIteration3D);
begin
  LyapunovVisits(It, EnsureRange(OptionI(It^.PVar, 24), 0, 100),
    EnsureRange(OptionI(It^.PVar, 28), 1, 100));
end;
