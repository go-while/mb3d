// Scalar equivalents of the i386 depth helpers shared by AmbHiQ and ColorSSAO.
procedure FirstATlevel(PIA: TPCardinalArray; PsiLight: TPsiLight5; Leng: Integer);
var x: Integer;
begin
    for x := 0 to Leng - 1 do
    begin
      if PsiLight.Zpos < $8000 then
        PIA[x] := (PCardinal(@PsiLight.RoughZposFine)^ and $FFFFFF00) shr 1
      else
        PIA[x] := 0;
      Inc(PsiLight);
    end;
end;

procedure SmoothDepthLine(PIA, SA: TPCardinalArray; Last, Step, Stride: Integer);
var i, a, b: Integer;
begin
    // SA is the unmodified row or column. Both averages truncate.
    for i := 0 to Last do
    begin
      a := Max(0, i - Step);
      b := Min(Last, i + Step);
      PIA[PtrInt(i) * Stride] := (SA[i] + ((SA[a] + SA[b]) shr 1)) shr 1;
    end;
end;

procedure SmoothH(PIA, SA: TPCardinalArray; Last, Step: Integer);
begin
    SmoothDepthLine(PIA, SA, Last, Step, 1);
end;

procedure SmoothV(PIA, SA: TPCardinalArray; Last, Step, RowBytes: Integer);
begin
    SmoothDepthLine(PIA, SA, Last, Step, RowBytes div SizeOf(Cardinal));
end;

// P points to RoughZposFine in the first of four packed light records.
function NotOnlyBackGround4(P: Pointer): Integer;
var i: Integer;
begin
    for i := 0 to 3 do
      if (PCardinal(PtrInt(P) + i * SizeOf(TsiLight5))^ and $80000000) = 0 then
        Exit(0);
    Result := Low(Integer);
end;

procedure MakeZP4(P: Pointer; var ZP: array of Integer);
var i: Integer;
begin
    for i := 0 to 3 do
      ZP[i] := (PCardinal(PtrInt(P) + i * SizeOf(TsiLight5))^ and $FFFFFF00) shr 1;
end;
