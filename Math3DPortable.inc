{ Portable implementations of Math3D's i386 routines. Keep this side independent
  of DivUtils (LCL) and TypeDefinitions (which imports Math3D). }
const
    // Same thresholds as TypeDefinitions.
    d1em100: Double = 1e-100;
    dNearOne: Double = 0.9999999;
    dNearMinusOne: Double = -0.9999999;

function Widen(X: Single): Double; inline;
begin
    Result := X;
end;

procedure FlipSingle(var A, B: Single);
var T: Single;
begin
    T := A;
    A := B;
    B := T;
end;

procedure FlipVecs(V1, V2: TPVec3D);
var T: TVec3D;
begin
    T := V1^;
    V1^ := V2^;
    V2^ := T;
end;

function NotZeroSVec(sv: TPSVec): LongBool;
begin
    // This is a bit test, including the sign bit of negative zero.
    Result := (PCardinal(@sv^[0])^ or PCardinal(@sv^[1])^ or PCardinal(@sv^[2])^) <> 0;
end;

procedure SVectorChangeSign(V1: TPSVec);
var i: Integer;
    bits: PCardinal;
begin
    for i := 0 to 2 do
    begin
      bits := @V1^[i];
      bits^ := bits^ xor $80000000;
    end;
end;

function YofSVec(sv: TPSVec): Single;
const
    r: Single = 0.30;
    g: Single = 0.59;
    b: Single = 0.11;
begin
    Result := Max0S(Widen(sv[0]) * r + Widen(sv[1]) * g + Widen(sv[2]) * b);
end;

function MaxOfSVec(sv: TPSVec): Single;
begin
    if sv[0] > sv[1] then Result := sv[0] else Result := sv[1];
    if not (Result > sv[2]) then Result := sv[2];
end;

{ Double7B stores bytes 1..7 of a little-endian IEEE double. Never read or
  write an eighth byte in the caller's packed record. }
function D7Bequal(d1, d2: Double7B): LongBool;
begin
    Result := CompareByte(d1, d2, SizeOf(d1)) = 0;
end;

function D7BtoDouble(const D7B: Double7B): Double;
var p: PByte;
begin
    Result := 0;
    p := @Result;
    Inc(p);
    Move(D7B, p^, SizeOf(D7B));
end;

function DoubleToD7B(const D: Double): Double7B;
var p: PByte;
begin
    p := @D;
    Inc(p);
    Move(p^, Result, SizeOf(Result));
end;

procedure MakeWNormalsFromDVec(PsiLight: TPLNormals; PDVec: TPVec3D);
var v: TVec3D;
    i: Integer;
begin
    v := NormaliseVectorTo(32767, PDVec^);
    // The i386 FISTP word instruction stores -32768 for an invalid
    // component. Rounding first to Int64 would truncate that to zero.
    for i := 0 to 2 do
      if IsNan(v[i]) then PsiLight^[i] := Low(SmallInt)
      else PsiLight^[i] := Round(v[i]);
end;

procedure SVecToNormals(const sv: TSVec; pn: Pointer);
var v: TVec3D;
begin
    v := SVecToDVec(sv);
    MakeWNormalsFromDVec(TPLNormals(pn), @v);
end;

function MakeSVecFromNormalsD(PsiLight: Pointer): TSVec;
const d3: Double = 3.0518509476e-5;
var i: Integer;
begin
    for i := 0 to 2 do Result[i] := TPLNormals(PsiLight)^[i] * d3;
    Result[3] := 0;
end;

function FastIntPow(const base: Single; const expo: Integer): Single;
var i: Cardinal;
    p: Double;
begin
    // Specular powers are powers of two. The x87 loop always squares once.
    p := Max0S(base);
    i := Cardinal(expo) shr 1;
    repeat
      p := p * p;
      i := i shr 1;
    until i = 0;
    Result := p;
end;

function FastPow(const x, y: Single): Single;
begin
    Result := x / (y - Widen(x) * y + x);
end;

function MakeSplineCoeff(const xs: Double): TSVec;
const sixth: Double = 1 / 6;
var a, c, d: Double;
begin
    d := xs * xs * xs * sixth;
    a := sixth + 0.5 * xs * (xs - 1) - d;
    c := xs + a - d - d;
    Result[0] := a;
    Result[1] := 1 - c - d - a;
    Result[2] := c;
    Result[3] := d;
end;

{$if defined(CPUX86_64) and defined(WIN64) and not defined(MB3D_PORTABLE_COPY)}
{$push}
{$asmmode intel}
// These run several times per ray step. The generic Move and FillChar cost
// more than the few words they handle. All inputs are read before any store,
// so overlapping vectors copy as with Move. Eight-byte loads match the
// preceding Double stores.
procedure ClearSVec(var sv: TSVec); assembler; nostackframe;
asm
  xor eax,eax
  mov [rcx],rax
  mov [rcx+8],rax
end;

procedure ClearDVec(var dv: TVec3D); assembler; nostackframe;
asm
  xor eax,eax
  mov [rcx],rax
  mov [rcx+8],rax
  mov [rcx+16],rax
end;

procedure mCopyVec(Vd, Vs: TPVec3D); assembler; nostackframe;
asm
  mov rax,[rdx]
  mov r8,[rdx+8]
  mov r9,[rdx+16]
  mov [rcx],rax
  mov [rcx+8],r8
  mov [rcx+16],r9
end;
{$pop}
{$else}
procedure ClearSVec(var sv: TSVec);
begin
    FillChar(sv, SizeOf(sv), 0);
end;

procedure ClearDVec(var dv: TVec3D);
begin
    FillChar(dv, SizeOf(dv), 0);
end;

procedure mCopyVec(Vd, Vs: TPVec3D);
begin
    Move(Vs^, Vd^, SizeOf(TVec3D));
end;
{$endif}

{ TSVec carries RGB or XYZ, sometimes with a fourth component. Match the
  SSE path for four-lane operations. In-place XYZ operations leave W alone. }
function Add2SVecsWeight2(const sv1, sv2: TSVec; const w2: Single): TSVec;
var i: Integer;
begin
    for i := 0 to 2 do Result[i] := sv1[i] + Widen(sv2[i]) * w2;
    Result[3] := 0;
end;

function LinInterpolate2SVecs(const sv1, sv2: TSVec; const w1: Single): TSVec;
var i: Integer;
begin
    for i := 0 to 3 do Result[i] := sv2[i] + w1 * (sv1[i] - sv2[i]);
end;

function Add2SVecsWeight(const sv1, sv2: TSVec; const w1, w2: Single): TSVec;
var i: Integer;
begin
    for i := 0 to 2 do Result[i] := sv1[i] * w1 + sv2[i] * w2;
    Result[3] := 0;
end;

procedure mClampSqrtSVecV(v: TPSVec);
var i: Integer;
begin
    for i := 0 to 2 do v[i] := Sqrt(Max0S(v[i]));
    v[3] := 0;
end;

procedure mClampSqrSVecV(v: TPSVec);
var i: Integer;
begin
    for i := 0 to 2 do v[i] := Sqr(Max0S(v[i]));
    v[3] := 0;
end;

procedure Clamp0SvecSSE(sv1: TPSVec);
var i: Integer;
begin
    for i := 0 to 3 do sv1[i] := Max0S(sv1[i]);
end;

function MinMaxSVecSSE(const smin, smax: Single; const V1: TSVec): TSVec;
var i: Integer;
begin
    Result := V1;
    for i := 0 to 3 do MinMaxSvar(smin, smax, Result[i]);
end;

function mSqrtSVec(const V1: TSVec): TSVec;
var i: Integer;
begin
    for i := 0 to 3 do Result[i] := Sqrt(V1[i]);
end;

function LengthOfVec(const V: TVec3D): Double;
begin
    Result := Sqrt(SqrLengthOfVec(V));
end;

function SqrLengthOfVec(const V: TVec3D): Double;
begin
    Result := Sqr(V[0]) + Sqr(V[1]) + Sqr(V[2]);
end;

function SqrLengthOfSVec(const V: TSVec): Single;
begin
    Result := DotOfSVectors(V, V);
end;

function NormaliseVector(V: TPVec3D): TVec3D;
begin
    Result := NormaliseVectorF(V^);
end;

procedure NormaliseVectorVar(var V: TVec3D);
begin
    V := NormaliseVectorF(V);
end;

function NormaliseVectorTo(const n: Double; const V: TVec3D): TVec3D; overload;
begin
    Result := ScaleVector(V, n / Sqrt(SqrLengthOfVec(V) + d1em100));
end;

procedure NormaliseVectorTo(const n: Double; V: TPVec3D); overload;
begin
    V^ := NormaliseVectorTo(n, V^);
end;

procedure NormaliseSVectorVar(var V: TSVec);
const epsilon: Single = 1e-30;
var d: Double;
    i: Integer;
begin
    // The in-place variant uses a different epsilon than NormaliseSVector.
    d := 1 / Sqrt(SqrLengthOfVec(SVecToDVec(V)) + epsilon);
    for i := 0 to 2 do V[i] := V[i] * d;
end;

function NormaliseSVector(const V: TSVec): TSVec;
begin
    Result := DVecToSVec(NormaliseVectorF(SVecToDVec(V)));
end;

{ Preserve the original rotation conventions. RotateVector uses matrix rows,
  RotateSVector, RotateSVectorS and RotateVectorS use columns. All operate
  in place, so compute the entire result before overwriting the input. }
procedure RotateVector(V: TPVec3D; M: TPMatrix3);
var t: TVec3D;
    i: Integer;
begin
    for i := 0 to 2 do t[i] := V[0] * M[i,0] + V[1] * M[i,1] + V[2] * M[i,2];
    V^ := t;
end;

procedure RotateVectorReverse(V: TPVec3D; M: TPMatrix3);
var t: TVec3D;
    i: Integer;
begin
    for i := 0 to 2 do t[i] := V[0] * M[0,i] + V[1] * M[1,i] + V[2] * M[2,i];
    V^ := t;
end;

procedure RotateSVector(V: TPSVec; M: TPMatrix3);
var t: TVec3D;
    i: Integer;
begin
    t := SVecToDVec(V^);
    RotateVectorReverse(@t, M);
    for i := 0 to 2 do V[i] := t[i];
end;

procedure RotateSVectorReverse(V: TPSVec; M: TPMatrix3);
var t: TVec3D;
    i: Integer;
begin
    t := SVecToDVec(V^);
    RotateVector(@t, M);
    for i := 0 to 2 do V[i] := t[i];
end;

procedure RotateSVectorS(V: TPSVec; M: TPSMatrix3);
var t: TSVec;
    i: Integer;
begin
    // The fourth output is the dot product with the padding column.
    for i := 0 to 3 do t[i] := V[0] * M[0,i] + V[1] * M[1,i] + V[2] * M[2,i];
    V^ := t;
end;

procedure RotateVectorS(V: TPVec3D; M: TPSMatrix3);
var t: TVec3D;
    i: Integer;
begin
    for i := 0 to 2 do t[i] := V[0] * M[0,i] + V[1] * M[1,i] + V[2] * M[2,i];
    V^ := t;
end;

procedure RotateVectorReverseS(V: TPVec3D; M: TPSMatrix3);
var t: TVec3D;
    i: Integer;
begin
    for i := 0 to 2 do t[i] := V[0] * M[i,0] + V[1] * M[i,1] + V[2] * M[i,2];
    V^ := t;
end;

procedure RotateSVectorReverseS(V: TPSVec; M: TPSMatrix3);
var t: TVec3D;
    i: Integer;
begin
    t := SVecToDVec(V^);
    RotateVectorReverseS(@t, M);
    for i := 0 to 2 do V[i] := t[i];
end;

{$if defined(CPUX86_64) and defined(WIN64)}
const X87AngleLimit = 9223372036854775808.0;
{$endif}

procedure BuildViewVectorDFOV(var xa, ya: Double; v: TPVec3D);
{$if defined(CPUX86_64) and defined(WIN64)}
var XArg, YArg, XX, YY, ZZ, SX, CX, SY, CY: Double;
begin
    // As on i386, normalize before storing each component as Double.
    XArg := xa;
    YArg := ya;
    if (Abs(XArg) >= X87AngleLimit) or (Abs(YArg) >= X87AngleLimit) then
    begin
        SinCosD(XArg, SX, CX);
        SinCosD(YArg, SY, CY);
        v^ := MakeVec(-SY, SX, CX * CY);
        NormaliseVectorVar(v^);
        Exit;
    end;
    {$push}
    {$asmmode intel}
    asm
      fld     XArg
      fsincos
      fld     YArg
      fsincos
      fmulp   st(2), st(0)
      fchs
      fld     st(0)
      fmul    st(0), st(1)
      fld     st(2)
      fmul    st(0), st(3)
      faddp
      fld     st(3)
      fmul    st(0), st(4)
      faddp
      fsqrt
      fld1
      fdivrp
      fmul    st(3), st(0)
      fmul    st(2), st(0)
      fmulp
      fstp    XX
      fstp    ZZ
      fstp    YY
    end;
    {$pop}
    v^ := MakeVec(XX, YY, ZZ);
end;

{$else}
var sx, cx, sy, cy: Double;
begin
    SinCosD(xa, sx, cx);
    SinCosD(ya, sy, cy);
    v^ := MakeVec(-sy, sx, cx * cy);
    NormaliseVectorVar(v^);
end;
{$endif}

procedure BuildViewVectorDSphereFOV(var xa, ya: Double; v: TPVec3D);
var sx, cx, sy, cy: Double;
begin
    SinCosD(xa, sx, cx);
    SinCosD(ya, sy, cy);
    v^ := MakeVec(-sy * cx, sx, cx * cy);
end;

procedure BuildViewVectorSphereFOV(var xa, ya: Double; v: TPSVec);
var t: TVec3D;
begin
    BuildViewVectorDSphereFOV(xa, ya, @t);
    v^ := DVecToSVec(t);
end;

procedure BuildViewVectorFOV(var xa, ya: Double; v: TPSVec);
var t: TVec3D;
begin
    BuildViewVectorDFOV(xa, ya, @t);
    v^ := DVecToSVec(t);
end;

function AddSVectors(const V1, V2: TSVec): TSVec; overload;
var i: Integer;
begin
    for i := 0 to 2 do Result[i] := V1[i] + V2[i];
    Result[3] := 0;
end;

procedure AddSVectors(V1: TPSVec; const V2: TSVec); overload;
var i: Integer;
begin
    for i := 0 to 2 do V1[i] := V1[i] + V2[i];
end;

function MakeSVecMultiplierFromDynFogCol(sv: TSVec): TSVec;
const scale: Single = 1 / 255;
var i: Integer;
begin
    for i := 0 to 2 do Result[i] := Clamp01S(1 - Widen(sv[i]) * scale);
    Result[3] := 0;
end;

procedure AddSVecWeightS(V1, V2: TPSVec; const W: Single); overload;
var t: TSVec;
    i: Integer;
begin
    for i := 0 to 3 do t[i] := V1[i] + V2[i] * W;
    V1^ := t;
end;

procedure AddSVecWeightS(var V1: TSVec; const V2: TSVec; const W: Single); overload;
begin
    AddSVecWeightS(@V1, @V2, W);
end;

function DotOfSVectors(const V1, V2: TSVec): Single;
begin
    Result := Widen(V1[0]) * V2[0] + Widen(V1[1]) * V2[1] + Widen(V1[2]) * V2[2];
end;

function SubtractVectors2s(const V1, V2: TVec3D): TSVec;
begin
    Result := DVecToSVec(SubtractVectors(V1, V2));
end;

function SubtractVectors(const V1, V2: TVec3D): TVec3D; overload;
var i: Integer;
begin
    for i := 0 to 2 do Result[i] := V1[i] - V2[i];
end;

function SubtractVectors(V1: TPVec3D; const V2: TVec3D): TVec3D; overload;
begin
    Result := SubtractVectors(V1^, V2);
end;

function SubtractVectors(const V1: TVec3D; V2: TPVec3D): TVec3D; overload;
begin
    Result := SubtractVectors(V1, V2^);
end;

function SubtractSVectors(V1: TPSVec; const V2: TSVec): TSVec;
var i: Integer;
begin
    for i := 0 to 2 do Result[i] := V1[i] - V2[i];
    Result[3] := 0;
end;

function AddSVecS(const V1: TSVec; const s: Single): TSVec;
var i: Integer;
begin
    for i := 0 to 2 do Result[i] := V1[i] + s;
    Result[3] := 0;
end;

procedure ScaleSVectorV(V1: TPSVec; const s: Single);
var i: Integer;
begin
    for i := 0 to 2 do V1[i] := V1[i] * s;
end;

function MultiplySVectors(const V1, V2: TSVec): TSVec;
var i: Integer;
begin
    for i := 0 to 2 do Result[i] := V1[i] * V2[i];
    Result[3] := 0;
end;

procedure MultiplySVectorsV(V1, V2: TPSVec); overload;
var i: Integer;
begin
    for i := 0 to 2 do V1[i] := V1[i] * V2[i];
end;

procedure MultiplySVectorsV(V1: TPSVec; const V2: TSVec); overload;
begin
    MultiplySVectorsV(V1, @V2);
end;

function ScaleSVector(const V1: TSVec; const s: Single): TSVec;
begin
    Result := ScaleSVectorD(@V1, s);
end;

function ScaleSVectorD(V1: TPSVec; const d: Double): TSVec;
var i: Integer;
begin
    for i := 0 to 2 do Result[i] := V1[i] * d;
    Result[3] := 0;
end;

procedure mAddVecWeight(V1, V2: TPVec3D; const W: Double);
begin
    mCopyAddVecWeight(V1, V1, V2, W);
end;

procedure mCopyAddVecWeight(V1, V2, V3: TPVec3D; const W: Double);
var t: TVec3D;
    i: Integer;
begin
    for i := 0 to 2 do t[i] := V2[i] + W * V3[i];
    V1^ := t;
end;

// The SSE2 dispatch variants finish reading their inputs before any stores.
procedure CopyVec4SSE2(V1, V2: TPVec4D);
begin
    Move(V2^, V1^, SizeOf(TVec4D));
end;

procedure AddSubVecWeightSSE2(V1, V2, V3: TPVec3D; const W: Double);
var t: TVec3D;
begin
    t := V1^;
    AddSubVecWeight(@t, V2, V3, W);
    V1^ := t;
end;

function MaxCS(s1, s2: Single): Single;
begin
    if s2 >= s1 then Result := s2 else Result := s1;
end;

function MinCS(const s1, s2: Single): Single;
begin
    if s2 >= s1 then Result := s1 else Result := s2;
end;

function Max0S(s: Single): Single;
begin
    if s >= 0 then Result := s else Result := 0;
end;

procedure MinMaxSvar(const smin, smax: Single; var s: Single);
begin
    if not (s > smin) then s := smin;
    if not (s < smax) then s := smax;
end;

function MinMaxCS(const smin, s, smax: Single): Single;
begin
    if not (s >= smin) then Result := smin else
    if s >= smax then Result := smax else Result := s;
end;

function Min0MaxCS(const s, smax: Single): Single;
begin
    Result := MinMaxCS(0, s, smax);
end;

function Min0MaxCD(const d, dmax: Double): Double;
begin
    if not (d >= 0) then Result := 0 else
    if d >= dmax then Result := dmax else Result := d;
end;

procedure MaxCDvar(var ds, ddest: Double);
begin
    if ds >= ddest then ddest := ds;
end;

procedure Clamp1Svar(var s: Single);
begin
    if not (s <= 1) then s := 1;
end;

function Clamp0D(const d: Double): Double;
begin
    if d >= 0 then Result := d else Result := 0;
end;

function Clamp01S(const sv: Single): Single;
begin
    Result := Min0MaxCS(sv, 1);
end;

function Clamp01D(const dv: Double): Double;
begin
    Result := Min0MaxCD(dv, 1);
end;

function MinCD(const s1, s2: Double): Double;
begin
    if s2 >= s1 then Result := s1 else Result := s2;
end;

function MaxCD(const s1, s2: Double): Double;
begin
    if s2 >= s1 then Result := s2 else Result := s1;
end;

function MaxAbsCD(const s1, s2: Double): Double;
begin
    if Abs(s2) >= Abs(s1) then Result := s2 else Result := s1;
end;

function MinAbsCD(const s1, s2: Double): Double;
begin
    if Abs(s2) >= Abs(s1) then Result := s1 else Result := s2;
end;

procedure SinCosD(const a: Double; var Sin, Cos: Double);
{$if defined(CPUX86_64) and defined(WIN64)}
var Angle: Double;
{$endif}
begin
    {$if defined(CPUX86_64) and defined(WIN64)}
    // FPC 3.2.2 uses FSINCOS and pops two values. At |a| >= 2^63 the
    // instruction leaves only its argument. Win64 scalar calls reduce
    // large finite angles without disturbing the caller's x87 stack.
    if Abs(a) >= X87AngleLimit then
    begin
        Angle := a;
        Sin := System.Sin(Angle);
        Cos := System.Cos(Angle);
        Exit;
    end;
    {$endif}
    Math.SinCos(a, Sin, Cos);
end;

procedure SinCosS(const a: Double; var Sin, Cos: Single);
var s, c: Double;
begin
    SinCosD(a, s, c);
    Sin := s;
    Cos := c;
end;

function FracSingle(const s: Single): Single;
begin
    Result := Frac(s);
end;
