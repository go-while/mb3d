// Static distance kernels for the optional stock objects. Keep the 53-bit
// worker precision, wider x87 exponent range and the original Double stores.
// R9 points at the current iteration, R10 at its packed constants.
{$push}
{$asmmode intel}

// The face index uses round-down through both angular folds.
procedure NativediamondIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  SavedCW, TargetCW, FloorCW: Word;
  FaceIndex: Integer;
  TX, TY, TZ, Scale, Dist, Ratio, Sector: Double;
  Theta, SectorCos, SectorSin, Facet, Phase, PhaseRatio, Turn: Double;
  Trap, ResultD: Double;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov FloorCW,$067F
    mov r9,It; mov r10,[r9+TIteration3D.PVar]
    mov rcx,x; mov rdx,y; mov r8,z
    fld qword ptr [rdx]; fld qword ptr [r10-40]; fld qword ptr [r10-24]; fxch st(1)
    fmulp st(2),st(0); fsubrp st(1),st(0); fld qword ptr [r8]
    fld qword ptr [r10-40]; fld qword ptr [r10-32]; fxch st(1); fmulp st(2),st(0)
    fsubrp st(1),st(0); fld qword ptr [rcx]; fld qword ptr [r10-40]
    fld qword ptr [r10-16]; fxch st(1); fmulp st(2),st(0); faddp st(1),st(0)
    fld dword ptr [r10-84]; fld dword ptr [r10-80]; fxch st(1); fmul st(0),st(4)
    fxch st(1); fmul st(0),st(3); faddp st(1),st(0); fld dword ptr [r10-76]
    fmul st(0),st(2); faddp st(1),st(0); fld dword ptr [r10-72]
    fld dword ptr [r10-68]; fld dword ptr [r10-64]; fxch st(2); fmul st(0),st(6)
    fxch st(1); fmul st(0),st(5); faddp st(1),st(0); fxch st(1); fmul st(0),st(3)
    faddp st(1),st(0); fld dword ptr [r10-60]; fld dword ptr [r10-56]
    fld dword ptr [r10-52]; fmulp st(5),st(0); fxch st(1); fmulp st(6),st(0)
    fmulp st(4),st(0); fxch st(3); faddp st(4),st(0); fxch st(3); faddp st(1),st(0)
    cmp dword ptr [r10-88],0; jz @Bounds
    fld qword ptr [rcx]; fld qword ptr [r10-40]; fld qword ptr [r10-16]; fxch st(2)
    fmulp st(1),st(0); faddp st(1),st(0); fstp TX; fld TX; fstp qword ptr [rcx]
    fld qword ptr [rdx]; fld qword ptr [r10-40]; fld qword ptr [r10-24]; fxch st(2)
    fmulp st(1),st(0); faddp st(1),st(0); fstp TY; fld TY; fstp qword ptr [rdx]
    fld qword ptr [r8]; fld qword ptr [r10-40]; fld qword ptr [r10-32]; fxch st(2)
    fmulp st(1),st(0); faddp st(1),st(0); fstp TZ; fld TZ; fstp qword ptr [r8]
    fld qword ptr [r10-40]; fstp Scale; fld Scale
    fmul qword ptr [r9+TIteration3D.VaryScale]
    fstp qword ptr [r9+TIteration3D.VaryScale]
  @Bounds:
    fld st(2); fmul st(0),st(3); fld st(2); fmul st(0),st(3); faddp st(1),st(0)
    fld st(1); fmul st(0),st(2); faddp st(1),st(0); fsqrt; fld st(0); fstp Dist
    fld qword ptr [r10+104]; fucomip st(0),st(1); fstp st(0); jna @Far
    // RC = down for the face index and the following distance.
    fldcw FloorCW
    fld1; fsubr st(0),st(2); fstp Dist
    fldpi; fld qword ptr [r10-48]; fmulp st(1),st(0); fld qword ptr [r10+96]
    fld st(2); fld st(5); fxch st(1)
    fpatan; fdiv st(0),st(2); fstp Ratio; fld Ratio; fistp FaceIndex
    fild FaceIndex; faddp st(1),st(0); fxch st(1); fst Sector; fmulp st(1),st(0)
    fstp Theta; fld Theta; fld st(0); fsin; fxch st(1); fcos; fstp SectorCos
    fstp SectorSin; fld st(2); fmul SectorSin; fld st(1); fmul SectorCos
    faddp st(1),st(0); fld qword ptr [r10]; fld qword ptr [r10+8]
    fld qword ptr [r10+56]; fxch st(2); fmul st(0),st(5); fxch st(1)
    fmul st(0),st(3); faddp st(1),st(0); fsubrp st(1),st(0); fld qword ptr [r10+24]
    fld qword ptr [r10+32]; fld qword ptr [r10+88]; fxch st(2); fmul st(0),st(6)
    fxch st(1); fmul st(0),st(4); faddp st(1),st(0); fsubrp st(1),st(0); fstp Facet
    fld qword ptr [r10+16]; fld qword ptr [r10+80]; fxch st(3); fsub st(0),st(5)
    fmulp st(1),st(0); fsubrp st(2),st(0); fld qword ptr [r10+96]; fmul Sector
    fchs; fstp Phase; fld Phase; fld st(0); fsin; fxch st(1); fcos; fstp SectorCos
    fstp SectorSin; fld st(4); fmul SectorSin; fld st(3); fmul SectorCos
    faddp st(1),st(0); fld st(5); fmul SectorCos; fld st(4); fmul SectorSin
    fsubp st(1),st(0); fxch st(1)
    fpatan; fld Sector; fdiv st(1),st(0); fxch st(1); fstp PhaseRatio
    fld PhaseRatio; fistp FaceIndex; fild FaceIndex; fmulp st(1),st(0); fstp Turn
    fxch st(4); fld Turn; fld st(0); fsin; fxch st(1); fcos; fstp SectorCos
    fstp SectorSin; fmul SectorSin; fxch st(2); fmul SectorCos; faddp st(2),st(0)
    fld qword ptr [r10+16]; fld qword ptr [r10+72]; fld st(4); fadd st(0),st(4)
    fmulp st(2),st(0); fsubp st(1),st(0); fld qword ptr [r10+40]
    fld qword ptr [r10+48]; fld qword ptr [r10+64]; fxch st(6); fmulp st(2),st(0)
    fmulp st(4),st(0); faddp st(3),st(0); fxch st(2); fsubrp st(3),st(0)
    fucomi st(0),st(2); fcmovbe st(0),st(2); fstp st(2); fld Facet
    fucomi st(0),st(2); fcmovbe st(0),st(2); fstp st(2); fld st(1); fxch st(1)
    fucomi st(0),st(2); fstp st(2); fcmovnbe st(0),st(1); fstp st(1); fxch st(1)
    fucomi st(0),st(1); fcmovbe st(0),st(1); fstp st(1); fld Dist
    fucomi st(0),st(1); fcmovbe st(0),st(1); fstp st(1); fstp Dist
    fld qword ptr [r10-104]; fild dword ptr [r9+TIteration3D.ItResultI]
    fld qword ptr [r10-96]; fxch st(1); fmulp st(2),st(0); faddp st(1),st(0)
    fstp Trap; fld Trap; fstp qword ptr [r9+TIteration3D.Dfree1]
    fldcw TargetCW
    jmp @Unscale
  @Far:
    fstp st(0); fstp st(0); fstp st(0)
  @Unscale:
    fld qword ptr [r10-40]; fdivr Dist; fstp ResultD; fld ResultD
    fstp qword ptr [r9+TIteration3D.Rout]
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r8','r9','r10'];
end;

// Select the wheel color only when its distance wins the body comparison.
procedure NativeeiffieCarIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  SavedCW, TargetCW: Word;
  TX, TY, TZ, Scale, WheelTrap, CarTrap, ResultD: Double;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov r9,It; mov r10,[r9+TIteration3D.PVar]
    mov rcx,x; mov rdx,y; mov r8,z
    fld qword ptr [rdx]; fld qword ptr [r10-40]; fld qword ptr [r10-24]; fxch st(1)
    fmulp st(2),st(0); fsubrp st(1),st(0); fld qword ptr [r8]
    fld qword ptr [r10-40]; fld qword ptr [r10-32]; fxch st(1); fmulp st(2),st(0)
    fsubrp st(1),st(0); fld qword ptr [rcx]; fld qword ptr [r10-40]
    fld qword ptr [r10-16]; fxch st(1); fmulp st(2),st(0); faddp st(1),st(0)
    fld dword ptr [r10-92]; fld dword ptr [r10-88]; fld dword ptr [r10-84]
    fxch st(2); fmul st(0),st(5); fxch st(1); fmul st(0),st(4); faddp st(1),st(0)
    fxch st(1); fmul st(0),st(2); faddp st(1),st(0); fld dword ptr [r10-80]
    fld dword ptr [r10-76]; fxch st(1); fmul st(0),st(5); fxch st(1)
    fmul st(0),st(4); faddp st(1),st(0); fld dword ptr [r10-72]; fmul st(0),st(3)
    faddp st(1),st(0); fld dword ptr [r10-68]; fld dword ptr [r10-64]
    fld dword ptr [r10-60]; fxch st(2); fmulp st(7),st(0); fmulp st(5),st(0)
    fxch st(4); faddp st(5),st(0); fxch st(2); fmulp st(3),st(0); fxch st(2)
    faddp st(3),st(0)
    cmp dword ptr [r10-96],0; jz @Bounds
    fld qword ptr [rcx]; fld qword ptr [r10-40]; fld qword ptr [r10-16]; fxch st(2)
    fmulp st(1),st(0); faddp st(1),st(0); fstp TX; fld TX; fstp qword ptr [rcx]
    fld qword ptr [rdx]; fld qword ptr [r10-40]; fld qword ptr [r10-24]; fxch st(2)
    fmulp st(1),st(0); faddp st(1),st(0); fstp TY; fld TY; fstp qword ptr [rdx]
    fld qword ptr [r8]; fld qword ptr [r10-40]; fld qword ptr [r10-32]; fxch st(2)
    fmulp st(1),st(0); faddp st(1),st(0); fstp TZ; fld TZ; fstp qword ptr [r8]
    fld qword ptr [r10-40]; fstp Scale; fld Scale
    fmul qword ptr [r9+TIteration3D.VaryScale]
    fstp qword ptr [r9+TIteration3D.VaryScale]
  @Bounds:
    fld st(2); fmul st(0),st(3); fld st(2); fmul st(0),st(3); fld st(2)
    fmul st(0),st(3); faddp st(1),st(0); fadd st(0),st(1); fsqrt; fld st(0)
    fld qword ptr [r10+96]; fucomip st(0),st(1); fstp st(0); jna @Far
    fstp st(0); fld qword ptr [r10+72]; fadd st(0),st(2); fld st(0)
    fmul st(0),st(1); faddp st(2),st(0); fxch st(1); fsqrt; fld qword ptr [r10+80]
    fsubrp st(2),st(0); fld qword ptr [r10+88]; fsubp st(1),st(0); fld st(3); fabs
    fld qword ptr [r10+48]; fsubp st(1),st(0); fldz; fxch st(3); fucomi st(0),st(3)
    fcmovbe st(0),st(3); fxch st(2); fucomi st(0),st(3); fcmovbe st(0),st(3)
    fxch st(1); fucomi st(0),st(3); fcmovbe st(0),st(3); fstp st(3); fxch st(2)
    fmul st(0),st(0); fxch st(2); fmul st(0),st(0); faddp st(2),st(0); fld st(0)
    fmulp st(1),st(0); faddp st(1),st(0); fsqrt; fld qword ptr [r10+8]
    fsubp st(1),st(0); fld1; fsubr st(0),st(4); fxch st(1); fucomi st(0),st(1)
    fcmovbe st(0),st(1); fstp st(1); fld qword ptr [r10+104]; fsubp st(2),st(0)
    fld qword ptr [r10+112]; fxch st(3); fabs; fld qword ptr [r10+56]
    fsubp st(1),st(0); fabs; fxch st(4); faddp st(3),st(0); fxch st(2); fabs
    fld qword ptr [r10+64]; fsubp st(1),st(0); fld st(1); fmul st(0),st(2)
    fxch st(1); fmul st(0),st(0); faddp st(1),st(0); fsqrt; fld qword ptr [r10+16]
    fxch st(2); fchs; fsubrp st(2),st(0); fld qword ptr [r10+40]; fsubr st(0),st(1)
    fld qword ptr [r10+16]; fsubr st(0),st(5); fldz; fxch st(4); fucomi st(0),st(4)
    fcmovbe st(0),st(4); fxch st(2); fucomi st(0),st(4); fcmovbe st(0),st(4)
    fxch st(1); fucomi st(0),st(4); fcmovbe st(0),st(4); fstp st(4); fxch st(3)
    fmul st(0),st(0); fxch st(3); fmul st(0),st(0); faddp st(3),st(0)
    fmul st(0),st(0); faddp st(2),st(0); fxch st(1); fsqrt; fld qword ptr [r10]
    fld qword ptr [r10+96]; fchs; fmul st(4),st(0); fxch st(4); fldl2e
    fmulp st(1),st(0); fld1; fld st(1); fprem; f2xm1; faddp st(1),st(0); fscale
    fxch st(1); fstp st(0); fxch st(2); fsubrp st(1),st(0); fmul st(0),st(3)
    fldl2e; fmulp st(1),st(0); fld1; fld st(1); fprem; f2xm1; faddp st(1),st(0)
    fscale; fxch st(1); fstp st(0); faddp st(1),st(0); fldln2; fxch st(1); fyl2x
    fdivrp st(2),st(0); fld qword ptr [r10+40]; fsubr st(0),st(1)
    fld qword ptr [r10+32]; fsubr st(0),st(4); fucomi st(0),st(1)
    fcmovbe st(0),st(1); fstp st(1); fchs; fxch st(2); fucomi st(0),st(2)
    fcmovbe st(0),st(2); fstp st(2); fld qword ptr [r10+104]; fsubp st(1),st(0)
    fldz; fld qword ptr [r10+24]; fsubp st(4),st(0); fld st(3); fucomip st(0),st(1)
    fcmovnbe st(0),st(3); fstp st(3); fld st(2); fmulp st(3),st(0); fld st(0)
    fmulp st(1),st(0); faddp st(2),st(0); fxch st(1); fsqrt
    fld qword ptr [r10+120]; fsubp st(1),st(0); fucomi st(0),st(1)
    fcmovnbe st(0),st(1); fucomi st(0),st(1); fstp st(1); jpe @Wheels
    jz @Body
  @Wheels:
    fld qword ptr [r10-48]; fstp WheelTrap; fld WheelTrap
    fstp qword ptr [r9+TIteration3D.Dfree1]; jmp @Unscale
  @Body:
    fld qword ptr [r10-56]; fstp CarTrap; fld CarTrap
    fstp qword ptr [r9+TIteration3D.Dfree1]; jmp @Unscale
  @Far:
    fstp st(3); fstp st(0); fstp st(0); fstp st(1)
  @Unscale:
    fld qword ptr [r10-40]; fdivp st(1),st(0); fstp ResultD; fld ResultD
    fstp qword ptr [r9+TIteration3D.Rout]
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r8','r9','r10'];
end;

// The stem and handle are tested only when the radial cut allows them.
procedure Nativeteapot(var x, y, z, w: Double; It: TPIteration3D);
var
  SavedCW, TargetCW: Word;
  Pt: TStockShape;
  PZ, PY, PX, Radius, WallD, Cap, StemOffset: Double;
begin
  Pt := StockShapePoint(x, y, z, It, 32, 64, 68);
  PX := Pt.X;
  PY := Pt.Y;
  PZ := Pt.Z;
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov r9,It; mov r10,[r9+TIteration3D.PVar]
    fld PZ; fld PY; fld PX; fld st(0); fmul dword ptr [r10-112]; fld st(2)
    fmul dword ptr [r10-116]; faddp st(1),st(0); fld st(3)
    fmul dword ptr [r10-120]; faddp st(1),st(0); fld st(1); fmul dword ptr [r10-88]
    fld st(3); fmul dword ptr [r10-92]; faddp st(1),st(0); fld st(4)
    fmul dword ptr [r10-96]; faddp st(1),st(0); fxch st(2)
    fmul dword ptr [r10-100]; fxch st(3); fmul dword ptr [r10-104]
    faddp st(3),st(0); fxch st(3); fmul dword ptr [r10-108]; faddp st(2),st(0)
    fstp PX; fstp PY; fchs; fstp PZ; fld PY; fmul st(0),st(0); fld PX
    fmul st(0),st(0); faddp st(1),st(0); fsqrt; fstp Radius; fld PZ
    fsub qword ptr [r10+72]; fst WallD; fldz; fcomp st(1); fnstsw ax; shr ah,1
    jnc @Bowl
    fmul st(0),st(0); fld Radius; fadd qword ptr [r10]; fmul st(0),st(0)
    faddp st(1),st(0); fsqrt; fsub qword ptr [r10+24]; jmp @Spout
  @Bowl:
    fstp st(0); fld Radius; fadd st(0),st(0); fsub PZ; fsub qword ptr [r10+32]
    fld qword ptr [r10+56]; fsub PZ; fst Cap; fcom st(1); fnstsw ax; shr ah,1
    jnc @Bottom
    fstp st(0); jmp @Clip
  @Bottom:
    fstp st(1)
  @Clip:
    fldz; fcompp; fnstsw ax; shr ah,1; jnc @Rim
    fld qword ptr [r10+40]; fsub Radius; fld st(0); fabs; fchs; faddp st(1),st(0)
    fmul qword ptr [r10+48]; fmul st(0),st(0); fld Cap; fmul st(0),st(0)
    faddp st(1),st(0); fsqrt; fadd qword ptr [r10+8]; jmp @Wall
  @Rim:
    fld Radius; fsub qword ptr [r10+64]; fmul st(0),st(0); fld WallD
    fmul st(0),st(0); faddp st(1),st(0); fsqrt; fadd qword ptr [r10+16]; fchs
  @Wall:
    fst WallD; fabs; fsub qword ptr [r10+24]; fld qword ptr [r10+72]; fcomp st(1)
    fnstsw ax; shr ah,1; jc @Finish
  @Spout:
    fld PX; fsub qword ptr [r10+104]; fld st(0); fld PZ; fadd qword ptr [r10+112]
    fld st(0); faddp st(2),st(0); fxch st(1); fmul qword ptr [r10+120]
    fstp StemOffset; fsubrp st(1),st(0); fmul qword ptr [r10+120]; fmul st(0),st(0)
    fld PY; fmul st(0),st(0); fmul qword ptr [r10+128]; faddp st(1),st(0); fsqrt
    fsub qword ptr [r10+136]; fld StemOffset; fmul qword ptr [r10+144]
    faddp st(1),st(0); fld StemOffset; fmul st(0),st(0); fmul qword ptr [r10+176]
    faddp st(1),st(0); fld StemOffset; fsub qword ptr [r10+96]; fabs
    fsub qword ptr [r10+96]; fcom st(1); fnstsw ax; shr ah,1; jnc @Edge
    fstp st(0); jmp @Shell
  @Edge:
    fstp st(1)
  @Shell:
    fst StemOffset; fsub qword ptr [r10+24]; fabs; fsub qword ptr [r10+24]; fld PZ
    fsub qword ptr [r10+88]; fcom st(1); fnstsw ax; shr ah,1; jnc @Upper
    fstp st(0); jmp @Handle
  @Upper:
    fstp st(1)
  @Handle:
    fld PZ; fsub qword ptr [r10+80]; fldz; fcomp st(1); fnstsw ax; shr ah,1
    jnc @Inner
    fmul st(0),st(0); fld PX; fadd qword ptr [r10+152]; fmul st(0),st(0)
    faddp st(1),st(0); fsqrt; fadd qword ptr [r10+16]; jmp @Loop
  @Inner:
    fmul st(0),st(0); fld PX; fadd qword ptr [r10+168]; fmul st(0),st(0)
    faddp st(1),st(0); fsqrt; fsub qword ptr [r10+160]
  @Loop:
    fmul st(0),st(0); fld PY; fmul st(0),st(0); faddp st(1),st(0); fsqrt
    fsub qword ptr [r10+32]; fcom st(1); fnstsw ax; shr ah,1; jna @Join
    fstp st(0); jmp @Inside
  @Join:
    fstp st(1)
  @Inside:
    fld WallD; fchs; fcom st(1); fnstsw ax; shr ah,1; jnc @Cavity
    fstp st(0); jmp @Cut
  @Cavity:
    fstp st(1)
  @Cut:
    fcom st(1); fnstsw ax; shr ah,1; jna @Outer
    fstp st(0); jmp @Neck
  @Outer:
    fstp st(1)
  @Neck:
    fld StemOffset; fchs; fcom st(1); fnstsw ax; shr ah,1; jnc @Lid
    fstp st(0); jmp @Finish
  @Lid:
    fstp st(1)
  @Finish:
    cmp dword ptr [r10-68],0; jnz @Color
    fdiv qword ptr [r10-32]
  @Color:
    fstp qword ptr [r9+TIteration3D.Rout]; fld qword ptr [r10-16]
    fild dword ptr [r9+TIteration3D.ItResultI]; fmul qword ptr [r10-76]
    faddp st(1),st(0); fabs; fstp qword ptr [r9+TIteration3D.Dfree1]
    fnclex; fldcw SavedCW
  end ['rax','r9','r10'];
end;

{$pop}
