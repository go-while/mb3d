{$push}
{$asmmode intel}
procedure ECmengerPoly(var x, y, z: Double; P: Pointer);
var
  Sides, Sides2, Strength, Strength2, PiValue, Corner, Shrink: Double;
  HalfSector, Period, SavedY, SavedZ, SavedFactor: Double;
  Style: Integer;
  SavedCW, TargetCW: Word;
begin
  Sides := Abs(OptionD(P, 96));
  Sides2 := Abs(OptionD(P, 104));
  Strength := OptionD(P, 112);
  Strength2 := OptionD(P, 120);
  Style := OptionI(P, 124) and $FF;
  PiValue := PDouble(P)[0];
  Corner := PDouble(P)[1];
  Shrink := PDouble(P)[2];
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rcx,x; mov rdx,y; mov r8,z
    // Passes 1 and 2 shape YZ then radius/X. Styles 1 and 2 undo
    // the fixed corner sectors in reverse order on passes 3 and 4.
    mov r10d,1
    fld PiValue; fdiv Sides; fst HalfSector; fadd st(0),st(0); fstp Period
    fld qword ptr [r8]; fld qword ptr [rdx]
  @Angle:
    fpatan; fabs
    mov r11d,256
  @Reduce:
    fcom HalfSector; fnstsw ax; test ah,$41; jnz @Cosine
    fsub Period
    dec r11d; jnz @Reduce
    // Tiny periods can make subtraction stall. FPREM1 reduces at
    // least 32 exponent bits per partial step for a finite divisor.
    fld Period; fxch st(1); mov r11d,40
  @Remainder:
    fprem1; fnstsw ax; test ah,4; jz @Reduced
    dec r11d; jnz @Remainder
  @Reduced:
    fstp st(1)
  @Cosine:
    fcos
    cmp r10d,3; jae @CornerFactor
    fld1; fsubp st(1),st(0)
    cmp r10d,1; jne @SecondStrength
    fld Strength; jmp @Blend
  @SecondStrength:
    fld Strength2
  @Blend:
    ftst; fnstsw ax; fabs; fmulp st(1),st(0); fld1; faddp st(1),st(0)
    test ah,1; jz @Blended
    fld1; fdivrp st(1),st(0)
  @Blended:
    cmp r10d,2; je @Apply
    // Only the Z product uses the stored copy of the first factor.
    fst SavedFactor
    fmul qword ptr [rdx]; fst SavedY; fmul st(0),st(0)
    fld SavedFactor; fmul qword ptr [r8]; fst SavedZ; fmul st(0),st(0)
    faddp st(1),st(0); fsqrt
    fld PiValue; fdiv Sides2; fst HalfSector; fadd st(0),st(0); fstp Period
    fld qword ptr [rcx]; inc r10d; jmp @Angle
  @Apply:
    fld st(0); fld st(0)
    fmul SavedY; fstp qword ptr [rdx]
    fmul SavedZ; fstp qword ptr [r8]
    fmul qword ptr [rcx]; fstp qword ptr [rcx]
    cmp Style,2; je @ApplyShrink
    cmp Style,1; jne @Restore
    jmp @Corners
  @ApplyShrink:
    fld qword ptr [r8]; fmul Shrink; fstp qword ptr [r8]
    fld qword ptr [rdx]; fmul Shrink; fstp qword ptr [rdx]
    fld qword ptr [rcx]; fmul Shrink; fstp qword ptr [rcx]
  @Corners:
    fld Corner; fst HalfSector; fadd st(0),st(0); fstp Period
    fld qword ptr [r8]; fmul st(0),st(0)
    fld qword ptr [rdx]; fmul st(0),st(0); faddp st(1),st(0); fsqrt
    fld qword ptr [rcx]; inc r10d; jmp @Angle
  @CornerFactor:
    fld1; fdivrp st(1),st(0)
    cmp r10d,4; je @Finish
    fld st(0); fld st(0)
    fmul qword ptr [rcx]; fstp qword ptr [rcx]
    fmul qword ptr [rdx]; fstp SavedY
    fmul qword ptr [r8]; fst SavedZ
    fld SavedY; inc r10d; jmp @Angle
  @Finish:
    fld st(0); fmul SavedY; fstp qword ptr [rdx]
    fmul SavedZ; fstp qword ptr [r8]
  @Restore:
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r8','r10','r11'];
end;

procedure ExtraMengerIFS_B_2v0(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  RotPos, PolyPos, PolyIter, Phase: Integer;
  Scale, CenterX, CenterY, CenterZ: Double;
  M11, M12, M13, M21, M22, M23, M31, M32, M33: Single;
  SavedCW, TargetCW: Word;
begin
  P := It^.PVar;
  Scale := OptionD(P, 16);
  CenterX := OptionD(P, 24);
  CenterY := OptionD(P, 32);
  CenterZ := OptionD(P, 40);
  RotPos := OptionI(P, 80) and $FF;
  PolyPos := OptionI(P, 84) and $FF;
  PolyIter := OptionI(P, 88) and $FF;
  if (PolyIter <> $FF) and (PolyIter <> (It^.ItResultI and $FF)) then
    PolyPos := 0;
  if RotPos in [1, 2] then
  begin
    M11 := OptionS(P, 44); M12 := OptionS(P, 48); M13 := OptionS(P, 52);
    M21 := OptionS(P, 56); M22 := OptionS(P, 60); M23 := OptionS(P, 64);
    M31 := OptionS(P, 68); M32 := OptionS(P, 72); M33 := OptionS(P, 76);
  end;
  for Phase := 1 to 2 do
  begin
    if PolyPos = Phase then ECmengerPoly(x, y, z, P);
    asm
      mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
      mov rcx,x; mov rdx,y; mov r8,z; mov r9,w
      mov eax,Phase; cmp eax,RotPos; je @Rotate
      cmp eax,1; je @Fold
      fld qword ptr [r8]; fld qword ptr [rdx]; fld qword ptr [rcx]
      jmp @ScaleAxes
    @Rotate:
      fld qword ptr [r8]; fld qword ptr [rdx]; fld qword ptr [rcx]
      // Input columns Y,X,Z and output rows 2,1,3.
      fld st(1); fmul M31; fld st(1); fmul M32; faddp st(1),st(0)
      fld st(3); fmul M33; faddp st(1),st(0)
      fld st(2); fmul M11; fld st(2); fmul M12; faddp st(1),st(0)
      fld st(4); fmul M13; faddp st(1),st(0)
      fxch st(3); fmul M21; fxch st(2); fmul M22; faddp st(2),st(0)
      fxch st(3); fmul M23; faddp st(1),st(0)
      cmp eax,2; je @ScaleAxes
      fstp qword ptr [rcx]; fstp qword ptr [rdx]; fstp qword ptr [r8]
    @Fold:
      fld qword ptr [r8]; fabs; fld qword ptr [rdx]; fabs; fld qword ptr [rcx]; fabs
      fcom st(1); fnstsw ax; test ah,1; jz @CompareXZ
      fxch st(1)
    @CompareXZ:
      fcom st(2); fnstsw ax; test ah,1; jz @CompareYZ
      fxch st(2)
    @CompareYZ:
      fxch st(1); fcom st(2); fnstsw ax; test ah,1; jz @Sorted
      fxch st(2)
    @Sorted:
      // Phase 2 starts with middle, largest, smallest.
      fstp qword ptr [rcx]; fstp qword ptr [rdx]; fstp qword ptr [r8]
      jmp @Restore
    @ScaleAxes:
      fld Scale; fld qword ptr [r9]; fmul st(0),st(1); fstp qword ptr [r9]
      fmul st(2),st(0); fmul st(1),st(0)
      fld st(0); fld1; fsubp st(1),st(0); fld st(0); fld st(0)
      fmul CenterX; fsubp st(5),st(0)
      fmul CenterY; fsubp st(3),st(0)
      // T = (Scale - 1) / Scale * CenterZ. Z = (T - Abs(Z - T)) * Scale.
      fdiv st(0),st(1); fmul CenterZ; fsub st(4),st(0); fxch st(4)
      fabs; fsubp st(4),st(0); fmulp st(3),st(0)
      fstp qword ptr [rdx]; fstp qword ptr [rcx]; fstp qword ptr [r8]
    @Restore:
      fnclex; fldcw SavedCW
    end ['rax','rcx','rdx','r8','r9'];
  end;
end;

procedure ExtraBmod_FernTransform(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  StemOffset, Scale, SinY, CosY, SinZ, CosZ, Clip: Single;
  Scale1, Sin1, Cos1, Scale2, Sin2, Cos2, Offset1, Offset2: Single;
  SavedCW, TargetCW: Word;
begin
  P := It^.PVar;
  StemOffset := OptionS(P, 12); Scale := OptionS(P, 16);
  SinY := OptionS(P, 20); CosY := OptionS(P, 24);
  SinZ := OptionS(P, 28); CosZ := OptionS(P, 32);
  Scale1 := OptionS(P, 36); Sin1 := OptionS(P, 40); Cos1 := OptionS(P, 44);
  Scale2 := OptionS(P, 48); Sin2 := OptionS(P, 52); Cos2 := OptionS(P, 56);
  Offset1 := OptionS(P, 60); Offset2 := OptionS(P, 64); Clip := OptionS(P, 68);
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rcx,x; mov rdx,y; mov r8,z
    fld qword ptr [r8]; fld qword ptr [rdx]; fld qword ptr [rcx]
    fld st(1); fabs; fmul Clip; fadd st(0),st(1); fchs
    fcomp StemOffset; fnstsw ax; test ah,1; jnz @Branch
    // The stem scales before both rotations.
    fadd StemOffset; fld Scale
    fmul st(3),st(0); fmul st(2),st(0); fmulp st(1),st(0)
    fld st(1); fmul CosY; fld st(1); fmul SinY; fsubp st(1),st(0)
    fxch st(2); fmul SinY; fxch st(1); fmul CosY; faddp st(1),st(0)
    fld st(2); fmul CosZ; fld st(1); fmul SinZ; fsubp st(1),st(0)
    fxch st(3); fmul SinZ; fxch st(1); fmul CosZ; faddp st(1),st(0)
    jmp @Store
  @Branch:
    fxch st(1); ftst; fnstsw ax; test ah,1; jnz @Negative
    fxch st(1); fadd Offset2
    fld st(1); fmul Cos2; fld st(1); fmul Sin2; fsubp st(1),st(0)
    fxch st(2); fmul Sin2; fxch st(1); fmul Cos2; faddp st(1),st(0)
    fld Scale2; jmp @ScaleBranch
  @Negative:
    // Unordered Y leaves the exchanged (-Y,X,Z) on the stack.
    fchs; ftst; fnstsw ax; test ah,1; jnz @Store
    fxch st(1); fadd Offset1
    fld st(1); fmul Cos1; fld st(1); fmul Sin1; fsubp st(1),st(0)
    fxch st(2); fmul Sin1; fxch st(1); fmul Cos1; faddp st(1),st(0)
    fld Scale1
  @ScaleBranch:
    fmul st(3),st(0); fmul st(2),st(0); fmulp st(1),st(0)
  @Store:
    fstp qword ptr [rcx]; fstp qword ptr [rdx]; fstp qword ptr [r8]
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r8'];
end;
{$pop}
