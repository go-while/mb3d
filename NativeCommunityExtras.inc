{$push}
{$asmmode intel}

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
