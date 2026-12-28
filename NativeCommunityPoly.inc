{$push}
{$asmmode intel}

procedure ECpolyScale(var y, z: Double; P: Pointer; Strength: Double;
  FromCircle: Boolean);
var
  SectorBase, Sides, HalfSector, Period, PolyStrength: Double;
  SavedCW, TargetCW: Word;
begin
  SectorBase := PDouble(P)[0];
  Sides := OptionD(P, 16);
  PolyStrength := OptionD(P, 24);
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rcx,y; mov rdx,z
    fld SectorBase; fdiv Sides; fst HalfSector
    fadd st(0),st(0); fstp Period
    // Keep FPATAN and FCOS live through the next arithmetic operation.
    fld qword ptr [rdx]; fld qword ptr [rcx]; fpatan; fabs
    fcom HalfSector; fnstsw ax; test ah,$41; jnz @Cosine
    fld Period; ftst; fnstsw ax; fstp st(0); test ah,$41; jnz @Skip
    mov r10d,1024
  @Subtract:
    fsub Period
    fcom HalfSector; fnstsw ax; test ah,$41; jnz @Cosine
    dec r10d; jnz @Subtract
    // Tiny sectors can stall subtraction. Reduce to the nearest sector.
    fld Period; fxch st(1); mov r10d,68
  @Remainder:
    fprem1; fnstsw ax; test ah,4; jz @Reduced
    dec r10d; jnz @Remainder
    fstp st(0); jmp @Skip
  @Reduced:
    fstp st(1)
  @Cosine:
    fcos; fld1; fsubp st(1),st(0)
    cmp FromCircle,0; je @Magnitude
    fmul Strength; fld1; faddp st(1),st(0)
    jmp @Apply
  @Magnitude:
    fld Strength; fabs; fmulp st(1),st(0); fld1; faddp st(1),st(0)
    // The original strength selects inversion even when the fade is negative.
    fld PolyStrength; ftst; fnstsw ax; fstp st(0); test ah,1; jz @Apply
    fld1; fdivrp st(1),st(0)
  @Apply:
    fld st(0); fmul qword ptr [rcx]; fstp qword ptr [rcx]
    fmul qword ptr [rdx]; fstp qword ptr [rdx]
    jmp @Restore
  @Skip:
    fstp st(0)
  @Restore:
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r10'];
end;

procedure ECpolyWindow(var y, z: Double; P: Pointer; Position: Double;
  Cyclic: Boolean);
var
  StartPos, EndPos, Fade, PolyStrength, Strength, Boundary: Double;
  CycleLength, CycleStart: Double;
  Active: Integer;
  SavedCW, TargetCW: Word;
begin
  PolyStrength := OptionD(P, 24);
  StartPos := OptionD(P, 32);
  Fade := OptionD(P, 40);
  EndPos := OptionD(P, 48);
  if Cyclic then
  begin
    CycleLength := Abs(OptionD(P, 56));
    CycleStart := OptionD(P, 64);
  end;
  Active := 0;
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    fld Position; cmp Cyclic,0; je @Window
    fabs; fadd CycleStart
    fcom CycleLength; fnstsw ax; test ah,$41; jnz @Window
    fld CycleLength; ftst; fnstsw ax; fstp st(0); test ah,$41; jnz @Skip
    mov ecx,1024
  @Subtract:
    fsub CycleLength
    fcom CycleLength; fnstsw ax; test ah,$41; jnz @Window
    dec ecx; jnz @Subtract
    // For positive multiples the strict comparison leaves a full cycle.
    fld CycleLength; fxch st(1); mov ecx,68
  @Remainder:
    fprem; fnstsw ax; test ah,4; jz @Reduced
    dec ecx; jnz @Remainder
    fstp st(0); jmp @Skip
  @Reduced:
    fstp st(1); ftst; fnstsw ax; test ah,$40; jz @Window
    test ah,1; jnz @Skip
    fstp st(0); fld CycleLength
  @Window:
    fcom StartPos; fnstsw ax; test ah,$41; jnz @Skip
    fcom EndPos; fnstsw ax; test ah,1; jz @Skip
    fld StartPos; fld Fade; fabs; faddp st(1),st(0); fstp Boundary
    fcom Boundary; fnstsw ax; test ah,1; jz @Upper
    fsub StartPos; jmp @Fade
  @Upper:
    fld EndPos; fld Fade; fabs; fchs; faddp st(1),st(0); fstp Boundary
    fcom Boundary; fnstsw ax; test ah,$41; jnz @Full
    fchs; fadd EndPos
  @Fade:
    fdiv Fade; fmul PolyStrength; jmp @Save
  @Full:
    fstp st(0); fld PolyStrength
  @Save:
    fstp Strength; mov Active,1; jmp @Restore
  @Skip:
    fstp st(0)
  @Restore:
    fnclex; fldcw SavedCW
  end ['rax','rcx'];
  if Active <> 0 then ECpolyScale(y, z, P, Strength, False);
end;

procedure ExtraBPolyCircleTransformV2(var x, y, z, w: Double; It: TPIteration3D);
begin
  ECpolyWindow(y, z, It^.PVar, x, False);
end;

procedure ExtraBPolyCircleTransformV2_W(var x, y, z, w: Double; It: TPIteration3D);
begin
  ECpolyWindow(y, z, It^.PVar, ExtIteration(It)^.J4, True);
end;

procedure ExtraBPolygonFromCircleV2(var x, y, z, w: Double; It: TPIteration3D);
begin
  ECpolyScale(y, z, It^.PVar, OptionD(It^.PVar, 24), True);
end;

procedure ExtraBPolygonToCircleV2(var x, y, z, w: Double; It: TPIteration3D);
begin
  ECpolyScale(y, z, It^.PVar, OptionD(It^.PVar, 24), False);
end;

procedure ECpolyTransform(var x, y, z: Double; P: Pointer; Kind: Integer);
var
  A, B, C, Scale, XOff, Strength: Double;
  KeepX, KeepY, KeepZ, U, V, PlusAxis, MinusAxis, ThirdAxis: Double;
  SumXY, FoldX, FoldY, FoldZ: Double;
  SavedCW, TargetCW: Word;
begin
  A := PDouble(P)[0];
  B := PDouble(P)[1];
  C := PDouble(P)[2];
  Scale := OptionD(P, 16);
  XOff := OptionD(P, 24);
  Strength := OptionD(P, 32);
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rcx,x; mov rdx,y; mov r8,z
    fld1; fsub Strength; fld st(0); fld st(0)
    fmul qword ptr [rcx]; fstp KeepX
    fmul qword ptr [rdx]; fstp KeepY
    fmul qword ptr [r8]; fstp KeepZ

    // U and V are stored as doubles before forming U+V and U-V.
    fld qword ptr [rcx]; fmul A
    fld qword ptr [r8]; fmul B; fchs; faddp st(1),st(0); fmul C; fstp U
    fld qword ptr [rdx]; fmul C; fstp V
    fld qword ptr [rcx]; fmul B
    fld qword ptr [r8]; fmul A; faddp st(1),st(0)
    fld U; fsub V
    fld U; fadd V
    cmp Kind,3; je @Absolute
    fmul st(0),st(0); fstp PlusAxis
    fmul st(0),st(0); fstp MinusAxis
    fmul st(0),st(0); fstp ThirdAxis
    jmp @Pairs
  @Absolute:
    fabs; fstp PlusAxis
    fabs; fstp MinusAxis
    fabs; fstp ThirdAxis
  @Pairs:
    // Only T2 takes roots. Keep each sum in x87 range until the fold.
    fld PlusAxis; fadd ThirdAxis
    cmp Kind,2; jne @ScaleX
    fsqrt
  @ScaleX:
    fsub XOff; fabs; fmul Scale; fmul C; fstp FoldX
    fld MinusAxis; fadd ThirdAxis
    cmp Kind,2; jne @ScaleY
    fsqrt
  @ScaleY:
    fsub XOff; fabs; fmul Scale; fmul C; fstp FoldY
    fld MinusAxis; fadd PlusAxis
    cmp Kind,2; jne @ScaleZ
    fsqrt
  @ScaleZ:
    fsub XOff; fabs; fmul Scale; fstp FoldZ

    fld FoldY; fadd FoldX
    fld FoldY; fsub FoldX; fmul Strength; fadd KeepY; fstp qword ptr [rdx]
    fstp SumXY
    fld SumXY; fmul A; fld FoldZ; fmul B; faddp st(1),st(0)
    fld SumXY; fmul B; fchs; fld FoldZ; fmul A; faddp st(1),st(0)
    fmul Strength; fadd KeepZ; fstp qword ptr [r8]
    fmul Strength; fadd KeepX; fstp qword ptr [rcx]
    fnclex; fldcw SavedCW
  end ['rcx','rdx','r8'];
end;
{$pop}

procedure ExtraBT2_Transform2V2(var x, y, z, w: Double; It: TPIteration3D);
begin
  ECpolyTransform(x, y, z, It^.PVar, 2);
end;

procedure ExtraBT3_Transform3V2(var x, y, z, w: Double; It: TPIteration3D);
begin
  ECpolyTransform(x, y, z, It^.PVar, 3);
end;

procedure ExtraBT4_Transform4V2(var x, y, z, w: Double; It: TPIteration3D);
begin
  ECpolyTransform(x, y, z, It^.PVar, 4);
end;
