program math_checks;

{$mode delphi}
{$apptype console}

{ Win64 selects Pascal automatically. Build with -dMB3D_PORTABLE_MATH on
  Win32 to run these checks without the GUI or the CPU detection unit. }
uses Math, TypeDefinitions, Math3D;

procedure Check(Condition: Boolean; const What: String);
begin
  if Condition then Exit;
  WriteLn('FAIL ', What);
  Halt(1);
end;

procedure CheckD(const V: TVec3D; X, Y, Z: Double; const What: String);
begin
  Check((Abs(V[0] - X) <= 1e-12) and (Abs(V[1] - Y) <= 1e-12) and
        (Abs(V[2] - Z) <= 1e-12), What);
end;

procedure CheckS(const V: TSVec; X, Y, Z, W: Double; const What: String);
begin
  Check((Abs(V[0] - X) <= 1e-6) and (Abs(V[1] - Y) <= 1e-6) and
        (Abs(V[2] - Z) <= 1e-6) and (Abs(V[3] - W) <= 1e-6), What);
end;

procedure CheckWeights;
type
  TWeightCase = record
    Base, Offset: TVec3D;
    Weight: Double;
  end;
const
  Original: TVec4D = (5, 6, 7, 8);
  // Both weighted-vector tables from DiagASMCheck, without the GUI harness.
  Cases: array[0..6] of TWeightCase = (
    (Base: (1, 2, 3); Offset: (4, 5, 6); Weight: 2),
    (Base: (0, 0, 0); Offset: (1e10, -1e10, 1e-10); Weight: 1),
    (Base: (-1.5, 2.7, -3.14159); Offset: (0.001, -999.9, 42); Weight: 0.5),
    (Base: (1e-300, 1e300, -1e150); Offset: (1e-300, 1e-300, 1e150); Weight: 1e-150),
    (Base: (1, 2, 3); Offset: (10, 20, 30); Weight: 0.1),
    (Base: (0, 0, 0); Offset: (1, 1, 1); Weight: 0),
    (Base: (-5.5, 3.3, 0); Offset: (2, -4, 8); Weight: -1.5));
var
  A, B: TVec3D;
  V: TVec4D;
  Expected, Tol: Double;
  i, j: Integer;
begin
  for i := Low(Cases) to High(Cases) do
  begin
    A := Cases[i].Base;
    mAddVecWeight(@A, @Cases[i].Offset, Cases[i].Weight);
    mCopyAddVecWeight(@B, @Cases[i].Base, @Cases[i].Offset, Cases[i].Weight);
    for j := 0 to 2 do
    begin
      Expected := Cases[i].Base[j] + Cases[i].Weight * Cases[i].Offset[j];
      Tol := 1e-12;
      if Abs(Expected) > 1 then Tol := Tol * Abs(Expected);
      Check(Abs(A[j] - Expected) <= Tol, 'DiagASMCheck weighted sum');
      Check(Abs(B[j] - Expected) <= Tol, 'DiagASMCheck weighted copy');
    end;
  end;

  A := MakeVec(1, -2, 3);
  B := MakeVec(4, 6, -8);
  mAddVecWeight(@A, @B, 0.5);
  CheckD(A, 3, 1, -1, 'weighted sum');
  mCopyAddVecWeight(@B, @A, @B, -0.5);
  CheckD(B, 1, -2, 3, 'destination aliases weighted vector');
  mCopyAddVecWeight(@A, @A, @B, 0);
  CheckD(A, 3, 1, -1, 'destination aliases base');
  mAddSubVecWeight(@A, @B, @A, 0.5);
  CheckD(A, 2, -0.5, 1, 'weighted difference with alias');
  mAddVecWeight(@B, @B, -1);
  CheckD(B, 0, 0, 0, 'self subtraction');
  mCopyVec4(@V, @Original);
  Check((V[0] = 5) and (V[1] = 6) and (V[2] = 7) and (V[3] = 8), 'copy four');
  mCopyVec(TPVec3D(@V[1]), TPVec3D(@V[0]));
  Check((V[0] = 5) and (V[1] = 5) and (V[2] = 6) and (V[3] = 7), 'overlap');

  A := MakeVec(3, -4, 0);
  CheckD(NormaliseVector(@A), 0.6, -0.8, 0, 'unit vector');
  NormaliseVectorTo(10, @A);
  CheckD(A, 6, -8, 0, 'rescale in place');
  ClearDVec(A);
  CheckD(NormaliseVector(@A), 0, 0, 0, 'zero vector');
end;

procedure CheckLanes;
const
  A: TSVec = (2, -4, 6, 8);
  B: TSVec = (4, 8, 2, -4);
var V: TSVec;
begin
  CheckS(AddSVectors(A, B), 6, 4, 8, 0, 'XYZ addition');
  V := A;
  AddSVectors(@V, B);
  CheckS(V, 6, 4, 8, 8, 'in-place XYZ addition');
  MultiplySVectorsV(@V, @V);
  CheckS(V, 36, 16, 64, 8, 'in-place multiply');
  CheckS(ScaleSVector4(A, -0.5), -1, 2, -3, -4, 'four-lane scaling');
  CheckS(A, 2, -4, 6, 8, 'scaling preserves input');
  V := MultiplySVectors(B, B);
  V[3] := 81;
  CheckS(mSqrtSVec(V), 4, 8, 2, 9, 'four-lane square root');
  CheckS(Add2SVecsWeight(A, B, 0.5, 0.25), 2, 0, 3.5, 0, 'weighted RGB');
  CheckS(Add2SVecsWeight2(A, B, 0.5), 4, 0, 7, 0, 'weighted RGB sum');
  CheckS(LinInterpolate2SVecs(A, B, 0.25), 3.5, 5, 3, -1, 'interpolation');
  V := A;
  AddSVecWeightS(V, B, 0.5);
  CheckS(V, 4, 0, 7, 6, 'four-lane weighted addition');
  Check(DotOfSVectors(A, B) = -12, 'dot ignores W');
  V := A;
  mClampSqrSVecV(@V);
  CheckS(V, 4, 0, 36, 0, 'clamp before squaring');
  mClampSqrtSVecV(@V);
  CheckS(V, 2, 0, 6, 0, 'clamped square root');
  ClearSVec(V);
  V[3] := 42;
  Check(not NotZeroSVec(@V), 'zero ignores W');
  SVectorChangeSign(@V);
  Check(NotZeroSVec(@V) and (V[3] = 42), 'negative zero bits');
  CheckS(mMinMaxSVec(0, 5, A), 2, 0, 5, 0, 'initial clamp dispatch');
  ChangeMathFuncsToSSE;
  CheckS(mMinMaxSVec(0, 5, A), 2, 0, 5, 5, 'four-lane clamp dispatch');
  V := B;
  mClamp0SVec(@V);
  CheckS(V, 4, 8, 2, 0, 'clamp W');
end;

procedure CheckPackedData;
const
  Encoded: Double7B = ($AB, $89, $67, $45, $23, $F1, $3F);
  N: TSVec = (0, -3, 4, 99);
var
  Bits: QWord;
  D: Double;
  Bytes: Double7B;
  Pixel: TsiLight5;
  V: TVec3D;
  Axes: TLightSD;
begin
  Bits := $3FF123456789ABCD;
  Move(Bits, D, SizeOf(D));
  Bytes := DoubleToD7B(D);
  Check(D7Bequal(Bytes, Encoded), 'double drops its low byte');
  Bytes[6] := 0;
  Check(not D7Bequal(Bytes, Encoded), 'compare seventh byte');
  D := D7BtoDouble(Encoded);
  Move(D, Bits, SizeOf(Bits));
  Check(Bits = $3FF123456789AB00, 'double restores zero low byte');

  V := MakeVec(3, -4, 0);
  Pixel.RoughZposFine := $A55A;
  MakeWNormalsFromDVec(TPLNormals(@Pixel), @V);
  Check((Pixel.NormalX = 19660) and (Pixel.NormalY = -26214) and
        (Pixel.NormalZ = 0) and (Pixel.RoughZposFine = $A55A), 'pack double normal');
  V := MakeVec(NaN, 1, 0);
  MakeWNormalsFromDVec(TPLNormals(@Pixel), @V);
  Check((Pixel.NormalX = Low(SmallInt)) and (Pixel.NormalY = Low(SmallInt)) and
        (Pixel.NormalZ = Low(SmallInt)) and (Pixel.RoughZposFine = $A55A),
        'invalid normal sentinel and adjacent data');
  SVecToNormals(N, @Pixel);
  Check((Pixel.NormalX = 0) and (Pixel.NormalY = -19660) and
        (Pixel.NormalZ = 26214) and (Pixel.RoughZposFine = $A55A), 'pack single normal');
  CheckS(MakeSVecFromNormalsD(@Pixel), 0, -19660 / 32767, 26214 / 32767, 0,
         'direct normal decode');
  Pixel.NormalY := -3;
  Pixel.NormalZ := 4;
  CheckS(MakeSVecFromNormals(@Pixel), 0, -0.6, 0.8, 0, 'normalize on decode');
  Pixel.NormalY := 0;
  Pixel.NormalZ := 0;
  CheckD(MakeDVecFromNormals(@Pixel), 0, 0, -1, 'missing normal fallback');

  V := MakeVec(0, 0, 1);
  Axes[0][3] := 9;
  Axes[1][3] := -9;
  MakeOrthoVecs(@V, @Axes[0]);
  CheckS(Axes[0], 0, -1, 0, 9, 'first tangent');
  CheckS(Axes[1], -1, 0, 0, -9, 'second tangent');
end;

procedure CheckRotations;
var
  M: TMatrix3;
  MS: TSMatrix3;
  V: TVec3D;
  S: TSVec;
  X, Y: Double;
begin
  BuildRotMatrix(0, 0, Pi / 2, @M);
  BuildRotMatrixS(0, 0, Pi / 2, @MS);
  V := MakeVec(1, 2, 3);
  S := DVecToSVec(V);
  S[3] := 7;
  RotateVector(@V, @M);
  CheckD(V, -2, 1, 3, 'double rows');
  RotateVectorReverse(@V, @M);
  CheckD(V, 1, 2, 3, 'double columns');
  RotateSVector(@S, @M);
  CheckS(S, 2, -1, 3, 7, 'single columns');
  RotateSVectorReverse(@S, @M);
  CheckS(S, 1, 2, 3, 7, 'single rows');
  MS[0,3] := 1;
  MS[1,3] := 2;
  MS[2,3] := 3;
  RotateSVectorS(@S, @MS);
  CheckS(S, 2, -1, 3, 14, 'padded column');
  RotateSVectorReverseS(@S, @MS);
  CheckS(S, 1, 2, 3, 14, 'reverse preserves W');
  RotateVectorS(@V, @MS);
  CheckD(V, 2, -1, 3, 'mixed columns');
  RotateVectorReverseS(@V, @MS);
  CheckD(V, 1, 2, 3, 'mixed rows');
  InvertSMatrix(@MS);
  RotateVectorS(@V, @MS);
  CheckD(V, -2, 1, 3, 'inverted matrix');

  X := Pi / 6;
  Y := Pi / 3;
  BuildViewVectorDFOV(X, Y, @V);
  CheckD(V, -2 * Sqrt(3 / 19), 2 / Sqrt(19), Sqrt(3 / 19), 'view normalization');
  BuildViewVectorFOV(X, Y, @S);
  CheckS(S, V[0], V[1], V[2], 0, 'single view');
  BuildViewVectorDSphereFOV(X, Y, @V);
  CheckD(V, -0.75, 0.5, Sqrt(3) / 4, 'spherical view');
  BuildViewVectorSphereFOV(X, Y, @S);
  CheckS(S, V[0], V[1], V[2], 0, 'single spherical view');
end;

{$if defined(CPUX86_64) and defined(WIN64)}
{$push}
{$asmmode intel}
procedure CheckLargeAngles;
const
  Inputs: array[0..4] of QWord = (
    $43DFFFFFFFFFFFFF, $43E0000000000000, QWord($C3E0000000000000),
    $43E0000000000001, $7FEFFFFFFFFFFFFF);
var
  I: Integer;
  A, S, C, Zero: Double;
  V: TVec3D;
  Before, After: Word;
begin
  Zero := 0;
  for I := Low(Inputs) to High(Inputs) do
  begin
    Move(Inputs[I], A, SizeOf(A));
    S := A;
    asm
      fnclex
      fnstsw Before
    end;
    SinCosD(S, S, C);
    asm fnstsw After end;
    Check((((Before xor After) and $3800) = 0) and ((After and $40) = 0),
      'SinCosD x87 stack');
    Check(Abs(Sqr(S) + Sqr(C) - 1) < 1e-12, 'SinCosD range');
    if I > 0 then
    begin
      Check((S = Sin(A)) and (C = Cos(A)), 'SinCosD large angle');
      BuildViewVectorDFOV(A, Zero, @V);
      CheckD(V, 0, S, C, 'large vertical view angle');
      BuildViewVectorDFOV(Zero, A, @V);
      CheckD(V, -S, 0, C, 'large horizontal view angle');
      asm fnstsw After end;
      Check((((Before xor After) and $3800) = 0) and ((After and $40) = 0),
        'BuildViewVectorDFOV x87 stack');
    end;
  end;
end;
{$pop}
{$endif}

begin
  {$if defined(CPUX86_64) and defined(WIN64)}
  CheckLargeAngles;
  {$endif}
  CheckLanes;
  ChangeMathFuncsToSSE2;
  CheckWeights;
  CheckPackedData;
  CheckRotations;
  Check(MaxAbsCD(-2, 2) = 2, 'absolute maximum tie');
  Check(MinAbsCD(-2, 2) = -2, 'absolute minimum tie');
  Check((Clamp01S(-1) = 0) and (Clamp01D(2) = 1), 'unit clamp');
  Check(FracSingle(-3.75) = -0.75, 'negative fraction');
  Check((FastIntPow(-1, 8) = 0) and (FastIntPow(0.5, 8) = 1 / 256), 'specular power');
  Check(Abs(FastPow(0.25, 2) - 1 / 7) < 1e-6, 'light attenuation');
  CheckS(MakeSplineCoeff(0.5), 1 / 48, 23 / 48, 23 / 48, 1 / 48, 'spline');
  WriteLn('PASS Math3D');
end.
