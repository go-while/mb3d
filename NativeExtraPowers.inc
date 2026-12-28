// Optional formulas from the diagnostic collection. Keep the 53-bit x87
// significand and the extended exponent range between Double stores.
// D0..D19 hold the original rounded intermediates. RCX/RDX/R8/R9 are
// x/y/z/w. RAX addresses the iteration record and R10 its options.
{$push}
{$asmmode intel}

// Three successive quadratic rotations. Add the Julia vector only once.
procedure NativeBuddhiRotX3(var x, y, z, w: Double; It: TPIteration3D);
var SavedCW, TargetCW: Word;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rax,It
    mov rcx,x; mov rdx,y; mov r8,z
    fld qword ptr [rcx]
    fld qword ptr [rdx]
    fld st(1)
    fld st(1)
    fxch st(1); fmul st(0),st(3)
    fxch st(1); fmul st(0),st(2)
    fxch st(3); fmulp st(2),st(0)
    fld st(0)
    fld qword ptr [r8]
    fxch st(3); fadd st(0),st(0)
    fxch st(1); fadd st(0),st(4)
    fxch st(2); fsubrp st(4),st(0)
    fld st(2)
    fxch st(2); fsqrt
    fxch st(2); fmul st(0),st(3)
    fxch st(2)
    fld1; fdivrp st(1),st(0); fmul st(1),st(0)
    fld st(1)
    fxch st(5); fmulp st(1),st(0)
    fld st(2)
    fxch st(5); fmul st(0),st(2)
    fxch st(4); fmul st(0),st(2)
    fxch st(2); fstp qword ptr [rdx]
    fxch st(4); fadd st(0),st(3)
    fxch st(1); fadd st(0),st(0)
    fxch st(3); fsubrp st(2),st(0); fsqrt
    fld st(3); fst qword ptr [rcx]
    fxch st(1)
    fld1; fdivrp st(1),st(0); fmul st(3),st(0)
    fld st(3)
    fxch st(3); fmulp st(1),st(0)
    fxch st(4); fmul st(0),st(1)
    fxch st(2); fmul st(0),st(3)
    fxch st(3); fst qword ptr [r8]; fmulp st(1),st(0)
    fld st(2)
    fxch st(1); fadd st(0),st(0)
    fxch st(4); fst qword ptr [rdx]
    fxch st(1); fadd st(0),st(2)
    fxch st(2); fsubrp st(3),st(0)
    fld st(0)
    fxch st(2); fsqrt
    fxch st(2); fmul st(0),st(1)
    fxch st(2)
    fld1; fdivrp st(1),st(0); fmul st(3),st(0); fmulp st(4),st(0)
    fld st(2); fmul st(0),st(3); faddp st(2),st(0)
    fld st(3); fmul st(0),st(4); faddp st(2),st(0)
    fxch st(1); fsqrt; fmul st(2),st(0); fmul st(1),st(0); fmulp st(3),st(0)
    fxch st(1); fadd qword ptr [rax+TIteration3D.J1]
    fxch st(1); fadd qword ptr [rax+TIteration3D.J2]
    fxch st(2); fadd qword ptr [rax+TIteration3D.J3]
    fxch st(1); fstp qword ptr [rcx]
    fxch st(1); fstp qword ptr [rdx]; fstp qword ptr [r8]
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r8'];
end;

// Quaternion variant. The scalar term also reads J4 from the extended record.
procedure NativeEiffieQ(var x, y, z, w: Double; It: TPIteration3D);
var SavedCW, TargetCW: Word;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rax,It
    mov rcx,x; mov rdx,y; mov r8,z; mov r9,w
    fld qword ptr [rcx]
    fld qword ptr [rdx]
    fld qword ptr [r8]
    fld st(2)
    fld st(2)
    fld qword ptr [r9]
    fxch st(1); fmul st(0),st(4)
    fxch st(2); fmul st(0),st(5)
    fld st(3)
    fxch st(1); fsubrp st(3),st(0)
    fld st(3)
    fxch st(1); fmul st(0),st(2)
    fxch st(1); fmul st(0),st(4)
    fld st(6)
    fxch st(4); fsubrp st(1),st(0)
    fld st(2)
    fxch st(4); fmul st(0),st(5)
    fxch st(4); fmul st(0),st(3); faddp st(1),st(0)
    fld st(6); fmul st(0),st(3)
    fxch st(7); fmul st(0),st(6)
    fxch st(1); fadd qword ptr [rax+TIteration3D.J1]
    fxch st(2); fsubrp st(1),st(0)
    fld st(5); fmulp st(5),st(0)
    fxch st(5); fmulp st(2),st(0)
    fxch st(5); faddp st(3),st(0)
    fxch st(3); fadd st(0),st(0)
    fxch st(3); fsubrp st(1),st(0)
    fxch st(1); fadd st(0),st(0)
    fxch st(2); fadd qword ptr [rax+TIteration3D.J2]
    fxch st(1); fadd st(0),st(0)
    fxch st(2); fadd qword ptr [rax+TIteration3Dext.J4-TIteration3Dext.C1]
    fxch st(3); fstp qword ptr [rcx]
    fxch st(1); fadd qword ptr [rax+TIteration3D.J3]
    fxch st(1); fstp qword ptr [rdx]
    fxch st(1); fstp qword ptr [r9]; fstp qword ptr [r8]
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r8','r9'];
end;

// Cubic terms with independent multipliers for Y, Z and the mixed term.
procedure Nativeqh_cubicbulb(var x, y, z, w: Double; It: TPIteration3D);
var SavedCW, TargetCW: Word;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rax,It
    mov r10,[rax+TIteration3D.PVar]
    mov rcx,x; mov rdx,y; mov r8,z
    fld qword ptr [rcx]
    fld qword ptr [r10-16]
    fld qword ptr [rdx]
    fld qword ptr [r10-24]
    fld qword ptr [r8]
    fld qword ptr [r10-32]
    fld st(5); fmul st(0),st(6); fmul st(0),st(6)
    fld st(6); fmul st(0),st(6); fmul st(0),st(5); fmul st(0),st(5); fsubp st(1),st(0)
    fld st(6); fmul st(0),st(4); fmul st(0),st(3); fmul st(0),st(3); fsubp st(1),st(0)
    fadd qword ptr [rax+TIteration3D.J1]; fstp qword ptr [rcx]
    fld st(3); fchs; fmul st(0),st(4); fmul st(0),st(4)
    fxch st(5); fmul st(0),st(4); fmul st(0),st(6); fmul st(0),st(6); faddp st(5),st(0)
    fld st(3); fmul st(0),st(1); fmul st(0),st(2); fmul st(0),st(2); fsubp st(5),st(0)
    fxch st(4); fadd qword ptr [rax+TIteration3D.J2]; fstp qword ptr [rdx]
    fld st(0); fmul st(0),st(1); fmul st(0),st(1)
    fxch st(2); fmul st(0),st(1); fmul st(0),st(5); fmulp st(5),st(0)
    fxch st(4); fsubp st(1),st(0)
    fxch st(2); fmulp st(3),st(0); fmul st(2),st(0); fmulp st(2),st(0)
    faddp st(1),st(0); fadd qword ptr [rax+TIteration3D.J3]; fstp qword ptr [r8]
    fnclex; fldcw SavedCW
  end ['rax','r10','rcx','rdx','r8'];
end;

// Seventh power with the original intermediate squares.
procedure NativeCosinePow7(var x, y, z, w: Double; It: TPIteration3D);
var SavedCW, TargetCW: Word;
    D0, D1, D2, D3, D4, D5: Double;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rax,It
    mov r10,[rax+TIteration3D.PVar]
    mov rcx,x; mov rdx,y; mov r8,z
    fld qword ptr [rcx]; fmul st(0),st(0)
    fld qword ptr [rdx]; fmul st(0),st(0)
    fld qword ptr [r8]; fmul st(0),st(0)
    fld st(2); fmul st(0),st(3)
    fld st(2); fmul st(0),st(3)
    fld st(2); fmul st(0),st(3)
    fxch st(2); fst D4; fmul st(0),st(5); fstp D0; fst D5; fmul st(0),st(3); fstp D1
    fld st(0); fmul st(0),st(2); fstp D2
    fld st(2); fadd st(0),st(4)
    fld st(0); fmul st(0),st(1)
    fld1
    fld qword ptr [r10+24]; fmul st(0),st(5)
    fxch st(2); fst D3; fmulp st(2),st(0)
    fld st(3); fmul st(0),st(3); fmul qword ptr [r10+32]; fsubp st(2),st(0)
    fxch st(1); fadd D2
    fld D3; fmul st(0),st(3); fdivr qword ptr [r10+16]; fmulp st(1),st(0)
    faddp st(1),st(0)
    fxch st(4); fmul D4
    fxch st(5); fmul D5
    fld qword ptr [r10]; fmul st(0),st(6)
    fld qword ptr [r10+8]; fmul st(0),st(2); faddp st(1),st(0); fadd D0
    fld D1; fmul qword ptr [r10+16]; faddp st(1),st(0); fmul qword ptr [rcx]
    fld st(5); fchs; fmulp st(1),st(0); fst qword ptr [rcx]
    fxch st(1); fmul qword ptr [r10]
    fxch st(6); fmul qword ptr [r10+8]; faddp st(6),st(0)
    fxch st(5); fadd D1
    fld D0; fmul qword ptr [r10+16]; faddp st(1),st(0); fmul qword ptr [rdx]
    fmulp st(4),st(0)
    fxch st(3); fst qword ptr [rdx]
    fld qword ptr [r10+16]; fmul st(0),st(4)
    fld qword ptr [r10+24]; fmulp st(3),st(0)
    fxch st(2); fadd D3
    fld qword ptr [r10+32]; fmulp st(4),st(0)
    fxch st(4); fmulp st(3),st(0)
    fxch st(2); fsubp st(3),st(0); fmulp st(2),st(0)
    fxch st(1); fadd D2
    fld qword ptr [r8]; fmulp st(1),st(0)
    fxch st(2); fadd qword ptr [rax+TIteration3D.J1]; fstp qword ptr [rcx]
    fadd qword ptr [rax+TIteration3D.J2]; fstp qword ptr [rdx]
    fadd qword ptr [rax+TIteration3D.J3]; fstp qword ptr [r8]
    fnclex; fldcw SavedCW
  end ['rax','r10','rcx','rdx','r8'];
end;

// Rotate and combine real and complex components with the phase options.
procedure NativeyesBoxtwo3finS(var x, y, z, w: Double; It: TPIteration3D);
var SavedCW, TargetCW: Word;
    D0: Double;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rax,It
    mov r10,[rax+TIteration3D.PVar]
    mov rcx,x; mov rdx,y; mov r8,z
    fld qword ptr [rcx]
    fld qword ptr [rdx]
    fld qword ptr [r8]
    fld qword ptr [r10-32]
    fld qword ptr [r10-64]
    fld st(3); fst D0; fmul st(4),st(0)
    fld st(5); fmul st(0),st(6); faddp st(5),st(0)
    fld st(3); fmul st(0),st(4); fadd st(0),st(5); fsqrt
    fxch st(6); fpatan
    fxch st(4); fsqrt
    fxch st(1)
    fxch st(3)
    fxch st(1); fpatan; fchs
    fld1; fsub st(5),st(0)
    fld st(5); fmul st(0),st(6)
    fld st(0); fmul st(0),st(7); fsubrp st(1),st(0); faddp st(6),st(0)
    fxch st(5); fmul st(0),st(2)
    fld st(0); fmul st(0),st(1)
    fxch st(6); fadd st(0),st(1)
    fxch st(1); fmul st(0),st(6); faddp st(6),st(0); faddp st(5),st(0)
    fmul st(0),st(1); fld st(0); fsin; fxch st(1); fcos; fmul st(0),st(5)
    fxch st(2); fmulp st(4),st(0)
    fxch st(3); fld st(0); fsin; fxch st(1); fcos; fmul st(0),st(2)
    fxch st(2); fmulp st(1),st(0); fadd qword ptr [r10-48]
    fxch st(4); fmulp st(3),st(0)
    fxch st(2); fadd qword ptr [r10-56]
    fxch st(2); fadd qword ptr [r10-40]; fmul st(0),st(1); fstp qword ptr [rcx]
    fmul st(2),st(0)
    fxch st(2); fstp qword ptr [rdx]; fmulp st(1),st(0); fstp qword ptr [r8]
    fnclex; fldcw SavedCW
  end ['rax','r10','rcx','rdx','r8'];
end;

// Weighted third, fourth, sixth and eighth powers. Zero P8 omits the eighth-power contribution.
procedure NativeSinePowSum(var x, y, z, w: Double; It: TPIteration3D);
var SavedCW, TargetCW: Word;
    D0, D1, D2, D3, D4, D5, D6, D7, D8, D9, D10, D11, D12, D13, D14, D15, D16, D17, D18, D19: Double;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rax,It
    mov r10,[rax+TIteration3D.PVar]
    mov rcx,x; mov rdx,y; mov r8,z
    fld qword ptr [rcx]
    fld st(0); fst D18
    fld st(0); fmulp st(1),st(0)
    fld qword ptr [rdx]
    fld st(0); fmul st(0),st(1)
    fld qword ptr [r8]; fst D14
    fld st(0); fmul st(0),st(1)
    fld st(0); fstp D2
    fld st(4); fadd st(0),st(3)
    fld st(0); fmul st(0),st(1); fst D10
    fxch st(1); fst D0; fmulp st(1),st(0); fstp D11
    fld st(4); fmul st(0),st(5)
    fld st(0); fstp D6
    fld st(3); fmul st(0),st(4); fstp D1
    fld st(1); fmul st(0),st(2); fst D4
    fxch st(1); fmul st(0),st(6); fstp D12
    fld D1; fmul st(0),st(4); fstp D13; fmulp st(1),st(0); fstp D15
    fxch st(4); fmul st(0),st(2); fst D7
    fld st(0); fmulp st(1),st(0); fstp D3
    fld D0; fsqrt
    fld st(0)
    fxch st(5); fmulp st(1),st(0); fst D8
    fld st(0); fmulp st(1),st(0); fstp D9
    fld qword ptr [r10-40]; fst D5
    fldz; fucomip st(0),st(1); fstp st(0)
    jpe @power189
    jz @power397
  @power189:
    fld1
    fld D15; fmul qword ptr [r10]; fmul D0
    fld D4
    fld st(0); fmul st(0),st(1); faddp st(2),st(0); fmul qword ptr [r10+8]; fmul D10
    faddp st(1),st(0)
    fld D2; fmul qword ptr [r10]; fmul D11; faddp st(1),st(0)
    fld D11; fmul D0; fdivp st(1),st(0); faddp st(1),st(0)
    fld D12; fmul qword ptr [r10]; fmul st(0),st(2)
    fld D6
    fld st(0); fmul st(0),st(1); faddp st(2),st(0)
    fld D3; fmul st(0),st(0); fmul qword ptr [r10+8]; faddp st(2),st(0)
    fld st(5); fmul qword ptr [r10]; fmul D13; faddp st(2),st(0)
    fld D1; fmul st(0),st(0); faddp st(2),st(0)
    fld st(2); fmul qword ptr [r10+32]; fmul D7; fstp D16; fmul qword ptr [r10+16]
    fmul st(0),st(3); fsubr D12
    fld st(5); fmul qword ptr [r10+16]; fmul D1; faddp st(1),st(0); fsub D13; fmul D16
    fstp D16
    fld D8; fmul qword ptr [r10+32]
    fld D0; fsub D2; fmulp st(1),st(0)
    fld D9; fmul qword ptr [r10+24]; fadd D4; fadd D10; fmulp st(1),st(0); fmul D5
    fstp D17; fmulp st(1),st(0); fstp D5
    fxch st(3)
    jmp @power417
  @power397:
    fld D5; fst D17; fstp D16
    fxch st(3)
  @power417:
    fdivr D14
    fld1
    fld st(1); fmul qword ptr [r10+56]; fmulp st(2),st(0); fsubrp st(1),st(0)
    fld st(3); fmul qword ptr [r10+56]; fsubr st(0),st(3); fmul st(0),st(1); fmul D18
    fstp D18
    fld st(2); fmul qword ptr [r10+56]; fsub st(0),st(4); fmulp st(1),st(0)
    fmulp st(1),st(0); fstp D19
    fld D0; fmul qword ptr [r10+56]
    fld D2
    fld st(0); fsubr st(0),st(2); fmul D14; fstp D14
    fld1
    fld D9; fmul qword ptr [r10+24]; fadd D4; fdiv D10; faddp st(1),st(0)
    fld D3; fmul qword ptr [r10+24]; fadd D6; fadd D1; fmul st(0),st(1)
    fxch st(5); fsubp st(4),st(0)
    fld D7; fmul qword ptr [r10+40]; fmulp st(1),st(0); fmul st(0),st(3)
    fld D8; fmul qword ptr [r10+40]
    fld D0; fsub st(0),st(3); fmulp st(1),st(0)
    fld1
    fld D9; fmul qword ptr [r10+48]
    fxch st(4); fsub D0; fmulp st(4),st(0)
    fxch st(3); fadd D15; fdiv D11; fsubp st(3),st(0)
    fld D12; fsub D13
    fld D3; fmul qword ptr [r10+48]; fmulp st(6),st(0); faddp st(5),st(0)
    fxch st(4); fmul st(0),st(2)
    fxch st(2); fmul D7
    fld D6; fadd D1; fmul qword ptr [r10+56]
    fld D3; fmul qword ptr [r10+64]; faddp st(1),st(0); fmulp st(1),st(0)
    fadd st(0),st(0)
    fld D2; fsubr st(4),st(0)
    fxch st(4); fmul D8
    fxch st(4); fmul qword ptr [r10+56]; fsub D0; fmulp st(4),st(0)
    fxch st(3); fadd st(0),st(0)
    fxch st(2); fmul qword ptr [r10-32]
    fxch st(3); fmul qword ptr [r10-32]
    fxch st(2); fmul qword ptr [r10-32]
    fld D18; fmul qword ptr [r10-16]
    fxch st(6); fmul qword ptr [r10-24]; faddp st(6),st(0)
    fxch st(3); faddp st(5),st(0)
    fld D19; fmul qword ptr [r10-16]
    fxch st(1); fmul qword ptr [r10-24]; faddp st(1),st(0); faddp st(1),st(0)
    fld D14; fmul qword ptr [r10-16]
    fxch st(3); fmul qword ptr [r10-24]; faddp st(3),st(0)
    fxch st(1); faddp st(2),st(0)
    fld st(2); fmul dword ptr [r10-56]
    fld st(1); fmul dword ptr [r10-60]; faddp st(1),st(0)
    fld st(2); fmul dword ptr [r10-64]; faddp st(1),st(0)
    fld st(3); fmul dword ptr [r10-68]
    fld st(2); fmul dword ptr [r10-72]; faddp st(1),st(0)
    fld st(3); fmul dword ptr [r10-76]; faddp st(1),st(0)
    fxch st(4); fmul dword ptr [r10-44]
    fxch st(2); fmul dword ptr [r10-48]; faddp st(2),st(0)
    fxch st(2); fmul dword ptr [r10-52]; faddp st(1),st(0); fadd D5
    fadd qword ptr [rax+TIteration3D.J1]; fstp qword ptr [rcx]; fadd D16
    fadd qword ptr [rax+TIteration3D.J2]; fstp qword ptr [rdx]
    fld D17; faddp st(1),st(0); fadd qword ptr [rax+TIteration3D.J3]
    fstp qword ptr [r8]
    fnclex; fldcw SavedCW
  end ['rax','r10','rcx','rdx','r8'];
end;

{$pop}
