{$push}
{$asmmode intel}
procedure ECspinRotate(var x, y, z: Double; P: Pointer);
var
  TwistStart, TwistMult, Angle, Fatness, QuarterTurn: Double;
  Distance, Factor, CosineD, SineD: Double;
  SavedCW, TargetCW: Word;
begin
  TwistStart := OptionD(P, 24);
  TwistMult := OptionD(P, 32);
  Angle := OptionD(P, 40);
  Fatness := OptionD(P, 72);
  QuarterTurn := PDouble(P)[0];
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rcx,x; mov rdx,y; mov r8,z
    fld qword ptr [rcx]; fsub TwistStart; fabs; fstp Distance
    fld qword ptr [rcx]; fcomp TwistStart; fnstsw ax; test ah,1; jz @Plain
    fld Distance; fmul Fatness; fchs; fld1; faddp st(1),st(0); fstp Factor
    fld Distance; fmul TwistMult; fadd QuarterTurn
    jmp @Turn
  @Plain:
    fld1; fstp Factor
    fld QuarterTurn
  @Turn:
    fadd Angle
    // FXAM sets C0 for infinities and NaNs. Only finite inputs use C2.
    fxam; fnstsw ax; test ah,1; jnz @Invalid
    fsincos; fnstsw ax; test ah,4; jz @Rotate
  @Invalid:
    fstp st(0)
    fldz; fldz; fdivp st(1),st(0); fld st(0)
  @Rotate:
    // The Z sum uses the live sine, the Y difference its rounded copy.
    fstp CosineD; fst SineD
    fld qword ptr [r8]; fmulp st(1),st(0)
    fld qword ptr [rdx]; fmul CosineD; faddp st(1),st(0)
    fld qword ptr [rdx]; fmul SineD
    fld qword ptr [r8]; fmul CosineD; fchs; faddp st(1),st(0)
    fld Factor; fmulp st(1),st(0); fstp qword ptr [rdx]
    fld Factor; fmulp st(1),st(0); fstp qword ptr [r8]
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r8'];
end;

// The difference can overflow Double before the translation cancels it.
procedure ECspinOffset(var x: Double; LeftValue, RightValue, Origin: Double);
var
  SavedCW, TargetCW: Word;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rcx,x
    fld LeftValue; fsub RightValue; fadd Origin; fstp qword ptr [rcx]
    fnclex; fldcw SavedCW
  end ['rcx'];
end;

procedure ECspinAccordion(var x: Double; P: Pointer);
var
  A, B, Cycle, Span, Width, Tail, Boundary, V, Half: Double;
  Descending, BeyondEnd, LastPart, Reflect: Boolean;
begin
  Cycle := Abs(OptionD(P, 56));
  if IsNan(Cycle) or (Cycle = 0) then Exit;
  A := OptionD(P, 48);
  B := OptionD(P, 64);
  Span := B - A;
  Descending := IsNan(Span) or (Span < 0);
  if Descending then
  begin
    if x > A then Exit;
    BeyondEnd := IsNan(x) or IsNan(B) or (x < B);
  end
  else
  begin
    if IsNan(x) or (x < A) then Exit;
    BeyondEnd := x > B;
  end;
  if BeyondEnd then
  begin
    ECspinOffset(x, x, B, A);
    Exit;
  end;
  if IsNan(Span) then Exit;

  Width := Cycle;
  if Abs(Span) < Width then Width := Abs(Span);
  if Descending then Width := -Width;
  Tail := Span;
  if IsInfinite(Span) and not IsInfinite(A) and not IsInfinite(B) then
  begin
    // An overflowing finite span needs one more exponent bit.
    Tail := B * 0.5 - A * 0.5;
    if not ECcycleReduce(Tail, Width * 0.5, Width * 0.5, Descending) then Exit;
    Tail := Tail * 2;
  end
  else if not ECcycleReduce(Tail, Width, Width, Descending) then Exit;

  Boundary := B - Tail;
  LastPart := ECcyclePast(x, Boundary, Descending) or (Descending and IsNan(Boundary));
  if LastPart then
  begin
    V := x - Boundary;
    Width := Tail;
  end
  else
  begin
    // Stock uses the original cycle for this limit, even if Width was clipped.
    if Descending then Cycle := -Cycle;
    V := x;
    if not ECcycleReduce(V, Cycle, A + Cycle, Descending) then Exit;
    V := V - A;
  end;
  Half := Width * PDouble(P)[2];
  if Descending then Reflect := IsNan(V) or (V <= Half)
  else Reflect := V >= Half;
  if Reflect and LastPart then
  begin
    ECspinOffset(x, B, x, A);
    Exit;
  end;
  if Reflect then V := (-V) + Width;
  x := V + A;
end;

procedure ECspinFold(var x: Double; P: Pointer);
var
  SavedMX, TargetMX: LongWord;
begin
  // Match masked, nearest-even arithmetic with gradual underflow.
  TargetMX := $1F80;
  asm
    stmxcsr SavedMX
    ldmxcsr TargetMX
  end;
  ECspinAccordion(x, P);
  asm
    ldmxcsr SavedMX
  end;
end;
{$pop}

procedure ExtraBSpinBobber_333(var x, y, z, w: Double; It: TPIteration3D);
begin
  ECspinFold(x, It^.PVar);
  ECspinRotate(x, y, z, It^.PVar);
end;

procedure ExtraBSpinBobber_333spintop(var x, y, z, w: Double; It: TPIteration3D);
begin
  ECspinRotate(x, y, z, It^.PVar);
  ECspinFold(x, It^.PVar);
end;
