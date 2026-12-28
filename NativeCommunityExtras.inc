{$push}
{$asmmode intel}

// Despite the name the published transform has no random input. Each
// axis folds to abs(v+1) - (abs(v-1)+v), retaining the exponent range
// until the common scale has been applied to all four components.
procedure ExtraAmazingRandom(var x, y, z, w: Double; It: TPIteration3D);
var
  TargetCW, SavedCW: Word;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rcx,x; mov rdx,y; mov r8,z; mov r9,w
    mov r10,It; mov r10,[r10+TIteration3D.PVar]
    fld1
    fld qword ptr [rcx]; fld st(0); fsub st(0),st(2); fabs; fadd st(0),st(1)
    fxch st(1); fadd st(0),st(2); fabs; fsubrp
    fld qword ptr [rdx]; fld st(0); fsub st(0),st(3); fabs; fadd st(0),st(1)
    fxch st(1); fadd st(0),st(3); fabs; fsubrp
    fld qword ptr [r8]; fld st(0); fsub st(0),st(4); fabs; fadd st(0),st(1)
    fxch st(1); fadd st(0),st(4); fabs; fsubrp

    // The minimum-radius branch also covers unordered comparisons.
    fld st(0); fmul st(0),st(1)
    fld st(2); fmul st(0),st(3); faddp
    fld st(3); fmul st(0),st(4); faddp
    fcom qword ptr [r10-32]; fnstsw ax; test ah,1; jz @AboveMinimum
    fstp st(0); fld qword ptr [r10-24]; jmp @Scale
  @AboveMinimum:
    fld1; fcom st(1); fnstsw ax; test ah,1; jnz @Outside
    fstp st(0); fdivr qword ptr [r10-16]; jmp @Scale
  @Outside:
    fstp st(0); fstp st(0); fld qword ptr [r10-16]
  @Scale:
    fld qword ptr [r9]; fmul st(0),st(1); fstp qword ptr [r9]
    fmul st(3),st(0); fmul st(2),st(0); fmulp
    fstp qword ptr [r8]; fstp qword ptr [rdx]; fstp qword ptr [rcx]
    fstp st(0)
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r8','r9','r10'];
end;

// Scap uses Y as the polar axis. The first three options control the
// powers and Z multiplier. The other three are unused in this version.
procedure ExtraScap(var x, y, z, w: Double; It: TPIteration3D);
var
  RadiusPower, Sa, Ca, Sb, Cb: Double;
  TargetCW, SavedCW: Word;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rcx,x; mov rdx,y; mov r8,z; mov r9,It
    mov r10,[r9+TIteration3D.PVar]
    // Preserve x^2+(y^2+z^2) and the original FYL2X path at the origin.
    fld qword ptr [rcx]; fmul st(0),st(0)
    fld qword ptr [rdx]; fmul st(0),st(0)
    fld qword ptr [r8]; fmul st(0),st(0); faddp; faddp; fsqrt
    fld qword ptr [r10-16]; fxch st(1); fabs; fyl2x
    fld1; fld st(1); fprem; f2xm1; faddp; fscale; fstp st(1)
    fstp RadiusPower

    fld qword ptr [rcx]; fmul st(0),st(0)
    fld qword ptr [r8]; fmul st(0),st(0); faddp; fsqrt
    fld qword ptr [rdx]; fpatan; fmul qword ptr [r10-16]; fsincos
    // C2 leaves the unreduced angle instead of a sine/cosine pair.
    // Supply the missing NaN locally without consuming a caller value.
    fnstsw ax; test ah,4; jz @Polar
    fldz; fdiv st(0),st(0); fxch st(1)
  @Polar:
    fstp Ca; fstp Sa
    fld qword ptr [rcx]; fld qword ptr [r8]; fpatan
    fmul qword ptr [r10-24]; fsincos
    fnstsw ax; test ah,4; jz @Azimuth
    fldz; fdiv st(0),st(0); fxch st(1)
  @Azimuth:
    fstp Cb; fstp Sb
    fld Sa; fmul Sb; fmul RadiusPower; fadd qword ptr [r9+TIteration3D.J1]
    fstp qword ptr [rcx]
    fld Ca; fmul RadiusPower; fadd qword ptr [r9+TIteration3D.J2]
    fstp qword ptr [rdx]
    fld Sa; fmul Cb; fmul qword ptr [r10-32]; fmul RadiusPower
    fadd qword ptr [r9+TIteration3D.J3]; fstp qword ptr [r8]
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r8','r9','r10'];
end;
{$pop}

procedure ExtraSinAziTwoStage(var x, y, z, w: Double; It: TPIteration3D);
begin
  PolarFourthThenSquare(x, y, z, It, PolarSin, PolarAzi);
end;
