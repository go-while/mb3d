{$push}
{$asmmode intel}

procedure ECbraidTwist(var y, z: Double; OriginalX, Twist, Thickness,
  QuarterTurn: Double; ScaleIfStill: Boolean);
var
  Scale, SineD, CosineD, TrigLimit: Double;
  SavedCW, TargetCW: Word;
begin
  TrigLimit := 9223372036854775808.0;
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rcx,y; mov rdx,z
    fld Thickness; fchs; fld1; faddp st(1),st(0); fstp Scale
    fld Twist; ftst; fnstsw ax; fstp st(0); test ah,$40; jnz @Still
    fld OriginalX; fmul Twist; fadd QuarterTurn
    // Only finite arguments below 2^63 give a reliable pair.
    fld st(0); fabs; fcomp TrigLimit; fnstsw ax; and ah,$41; cmp ah,1
    jne @Invalid
    fsincos
    // The Z sum uses the live sine, the Y difference uses its Double copy.
    fstp CosineD; fst SineD
    fld qword ptr [rdx]; fmulp st(1),st(0)
    fld qword ptr [rcx]; fmul CosineD; faddp st(1),st(0)
    fld qword ptr [rcx]; fmul SineD
    fld qword ptr [rdx]; fmul CosineD; fchs; faddp st(1),st(0)
    fmul Scale; fstp qword ptr [rcx]
    fmul Scale; fstp qword ptr [rdx]
    jmp @Restore
  @Invalid:
    fstp st(0); fldz; fldz; fdivp st(1),st(0)
    fst qword ptr [rcx]; fstp qword ptr [rdx]
    jmp @Restore
  @Still:
    cmp ScaleIfStill,0; je @Restore
    fld Scale; fmul qword ptr [rcx]; fstp qword ptr [rcx]
    fld Scale; fmul qword ptr [rdx]; fstp qword ptr [rdx]
  @Restore:
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx'];
end;

procedure ECbraidAccordion(var x: Double; FirstX, Cycle, LastX, Half: Double);
var
  Width, Step, Stride, CycleLimit, Tail, Cut, Midpoint: Double;
  SavedCW, TargetCW: Word;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov r10,x
    fld Cycle; ftst; fnstsw ax; test ah,$40; jnz @Discard
    fabs; fstp Width
    // CL is the FCOM result for "past" in the direction of the interval.
    fld LastX; fsub FirstX; ftst; fnstsw ax; and eax,$100; shr eax,8
    mov ecx,eax
    fabs; fcom Width; fnstsw ax; test ah,1; jnz @Clipped
    fstp st(0); fld Width
  @Clipped:
    test cl,cl; jz @Ascending
    fchs; fstp Step
    fld Width; fchs; fstp Width
    fld qword ptr [r10]; fcom FirstX; fnstsw ax; test ah,$41; jz @Discard
    fcom LastX; fnstsw ax; test ah,1; jnz @Beyond
    jmp @Inside
  @Ascending:
    fstp Step
    fld qword ptr [r10]; fcom FirstX; fnstsw ax; test ah,1; jnz @Discard
    fcom LastX; fnstsw ax; test ah,$41; jz @Beyond
  @Inside:
    fstp st(0)
    // First reduce the span, then the coordinate in the full cycles.
    xor r9d,r9d
    fld Step; fst Stride; fstp CycleLimit
    fld LastX; fsub FirstX
  @Reduce:
    mov r8d,4096
  @Check:
    fcom CycleLimit; fnstsw ax; and ah,$41; cmp ah,cl; jne @Reduced
    test r8d,r8d; jz @Fallback
    fsub Stride; dec r8d; jmp @Check
  @Fallback:
    // Large ratios can stall subtraction. Keep the final endpoint inclusive.
    test r9d,r9d; jz @Remainder
    fsub FirstX
  @Remainder:
    fld Stride; fxch st(1); mov r8d,80
  @Partial:
    fprem; fnstsw ax; test ah,4; jz @FinishRemainder
    dec r8d; jnz @Partial
    fstp st(0); jmp @Discard
  @FinishRemainder:
    fstp st(1); ftst; fnstsw ax; and ah,$41; cmp ah,$40; jne @Nonzero
    fstp st(0); fld Stride
  @Nonzero:
    test r9d,r9d; jnz @FullDelta
    jmp @Span
  @Reduced:
    test r9d,r9d; jnz @Coordinate
  @Span:
    fstp Tail
    fld LastX; fsub Tail; fstp Cut
    fld qword ptr [r10]; fcom Cut; fnstsw ax; and ah,$41; cmp ah,cl
    je @InTail
    inc r9d
    fld FirstX; fld Width; fst Stride; faddp st(1),st(0); fstp CycleLimit
    jmp @Reduce
  @Coordinate:
    fsub FirstX
  @FullDelta:
    fld Step; jmp @Fold
  @InTail:
    fsub Cut; fld Tail
  @Fold:
    fmul Half; fstp Midpoint
    fcom Midpoint; fnstsw ax; test cl,cl; jnz @DescendingFold
    test ah,1; jnz @AddStart
    jmp @Mirror
  @DescendingFold:
    test ah,$41; jz @AddStart
  @Mirror:
    test r9d,r9d; jz @MirrorTail
    fchs; fld Step; faddp st(1),st(0); jmp @AddStart
  @MirrorTail:
    fstp st(0); fld LastX; fld qword ptr [r10]; fchs; faddp st(1),st(0)
    jmp @AddStart
  @Beyond:
    fsub LastX
  @AddStart:
    fadd FirstX; fstp qword ptr [r10]; jmp @Restore
  @Discard:
    fstp st(0)
  @Restore:
    fnclex; fldcw SavedCW
  end ['rax','rcx','r8','r9','r10'];
end;

procedure ECbraidSplit(var y, z: Double; OriginalX: Double; P: Pointer;
  PhaseOffset: Double);
var
  QuarterTurn, Twice, Half, Splits, Radius, Strength1, Length1,
  Strength2, Length2, Center, Phase, PhaseStep, Turn, Sector,
  Shift, Magnitude, TrigLimit: Double;
  SavedCW, TargetCW: Word;
begin
  QuarterTurn := PDouble(P)[0];
  Twice := PDouble(P)[1];
  Half := PDouble(P)[2];
  Strength1 := OptionD(P, 80);
  Length1 := OptionD(P, 88);
  Strength2 := OptionD(P, 96);
  Length2 := OptionD(P, 104);
  Splits := OptionD(P, 112);
  Radius := OptionD(P, 120);
  TrigLimit := 9223372036854775808.0;
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rcx,y; mov rdx,z
    fld QuarterTurn; fmul Half
    fld Splits; fsub PhaseOffset; fdiv Splits; fmulp st(1),st(0); fstp Phase
    fld QuarterTurn; fmul Twice; fdiv Splits; fst Center
    fmul Twice; fld Splits; fld1; fchs; faddp st(1),st(0)
    fmulp st(1),st(0); fstp PhaseStep
    fld QuarterTurn; fmul Twice; fmul Twice; fst Turn; fdiv Splits; fstp Sector

    fld qword ptr [rdx]; fld qword ptr [rcx]; fpatan
    ftst; fnstsw ax; test ah,1; jz @Choose
    fadd Turn
  @Choose:
    fcom Sector; fnstsw ax; test ah,$41; jnz @Chosen
    fld Sector; ftst; fnstsw ax; fstp st(0); test ah,$41; jnz @Invalid
    mov r8d,4096
  @Advance:
    fld Center; fadd Sector; fstp Center
    fld Phase; fadd PhaseStep; fstp Phase
    fsub Sector
    fcom Sector; fnstsw ax; test ah,$41; jnz @Chosen
    dec r8d; jnz @Advance
    // Approximate the remaining count as ceil(angle / sector) - 1.
    fld st(0); fdiv Sector; frndint
    fld st(0); fmul Sector; fcomp st(2); fnstsw ax; test ah,1; jnz @Skip
    fld1; fsubp st(1),st(0)
  @Skip:
    fld st(0); fmul Sector; fadd Center; fstp Center
    fmul PhaseStep; fadd Phase; fstp Phase
  @Chosen:
    fstp st(0)
    fld Center
    fld st(0); fabs; fcomp TrigLimit; fnstsw ax; and ah,$41; cmp ah,1
    jne @Invalid
    fsincos
    fld OriginalX; fmul Length1; fcos
    fmul Radius; fmul Strength1; fadd Radius; fst Shift
    fmulp st(1),st(0); fchs; fadd qword ptr [rcx]; fstp qword ptr [rcx]
    fld Shift; fmulp st(1),st(0); fchs; fadd qword ptr [rdx]; fstp qword ptr [rdx]

    fld qword ptr [rcx]; fmul st(0),st(0)
    fld qword ptr [rdx]; fmul st(0),st(0); faddp st(1),st(0); fsqrt
    fld OriginalX; fmul Length2; fcos
    fmul Radius; fmul Strength2; faddp st(1),st(0); fstp Magnitude
    fld qword ptr [rdx]; fld qword ptr [rcx]; fpatan; fadd Phase
    fld st(0); fabs; fcomp TrigLimit; fnstsw ax; and ah,$41; cmp ah,1
    jne @Invalid
    fsincos
    fmul Magnitude; fstp qword ptr [rcx]
    fmul Magnitude; fstp qword ptr [rdx]
    jmp @Restore
  @Invalid:
    fstp st(0); fldz; fldz; fdivp st(1),st(0)
    fst qword ptr [rcx]; fstp qword ptr [rdx]
  @Restore:
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r8'];
end;

procedure ECbraidPolygon(var y, z: Double; Sides, Smoothing, PiValue: Double);
var
  HalfSector, Period, NegSmooth: Double;
  SavedCW, TargetCW: Word;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rcx,y; mov rdx,z
    fld Smoothing; ftst; fnstsw ax; test ah,$40; jnz @Discard
    fchs; fstp NegSmooth
    fld PiValue; fdiv Sides; fst HalfSector; fadd st(0),st(0); fstp Period
    fld qword ptr [rdx]; fld qword ptr [rcx]; fpatan; fabs
    fcom HalfSector; fnstsw ax; test ah,$41; jnz @Cosine
    fld Period; ftst; fnstsw ax; fstp st(0); test ah,$41; jnz @Discard
    mov r8d,4096
  @Reduce:
    fsub Period
    fcom HalfSector; fnstsw ax; test ah,$41; jnz @Cosine
    dec r8d; jnz @Reduce
    fld Period; fxch st(1); mov r8d,80
  @Partial:
    fprem1; fnstsw ax; test ah,4; jz @Remainder
    dec r8d; jnz @Partial
    fstp st(0); jmp @Discard
  @Remainder:
    fstp st(1)
  @Cosine:
    fcos; fld1; fsubp st(1),st(0)
    fld NegSmooth; fabs; fmulp st(1),st(0); fld1; faddp st(1),st(0)
    fld NegSmooth; ftst; fnstsw ax; fstp st(0); test ah,1; jz @Apply
    fld1; fdivrp st(1),st(0)
  @Apply:
    fld st(0); fmul qword ptr [rcx]; fstp qword ptr [rcx]
    fmul qword ptr [rdx]; fstp qword ptr [rdx]
    jmp @Restore
  @Discard:
    fstp st(0)
  @Restore:
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r8'];
end;
{$pop}

type
  ECbraidVersion = (ECbraidAfter, ECbraidV3, ECbraidAlpha);

procedure ECbraidApply(var x, y, z: Double; It: TPIteration3D;
  Version: ECbraidVersion);
var
  P: Pointer;
  OriginalX, PhaseOffset: Double;
begin
  P := It^.PVar;
  OriginalX := x;
  if Version = ECbraidAfter then
  begin
    ECbraidTwist(y, z, OriginalX, OptionD(P, 32), OptionD(P, 72),
      PDouble(P)[0], False);
    PhaseOffset := 0;
  end
  else
  begin
    ECbraidTwist(y, z, OriginalX, OptionD(P, 72), OptionD(P, 128),
      PDouble(P)[0], True);
    PhaseOffset := PDouble(P)[3];
  end;
  ECbraidAccordion(x, OptionD(P, 48), OptionD(P, 56), OptionD(P, 64),
    PDouble(P)[2]);
  ECbraidSplit(y, z, OriginalX, P, PhaseOffset);
  if Version = ECbraidV3 then
    ECbraidPolygon(y, z, OptionD(P, 32), OptionD(P, 40), PDouble(P)[4]);
  if Version <> ECbraidAfter then ExtIteration(It)^.J4 := OriginalX;
end;

procedure ExtraBTwistBraid_V3v2after(var x, y, z, w: Double; It: TPIteration3D);
begin
  ECbraidApply(x, y, z, It, ECbraidAfter);
end;

procedure ExtraBTwistBraid_V3v3(var x, y, z, w: Double; It: TPIteration3D);
begin
  ECbraidApply(x, y, z, It, ECbraidV3);
end;

procedure ExtraBTwistBraid_V4v0alpha(var x, y, z, w: Double; It: TPIteration3D);
begin
  ECbraidApply(x, y, z, It, ECbraidAlpha);
end;
