// Optional math from the 1.99.37 formula collection. Each of these files
// is selected by its exact normalized digest and installed separately.

function ECcyclePast(V, Limit: Double; Descending: Boolean): Boolean; inline;
begin
  if Descending then Result := V < Limit
  else Result := V > Limit;
end;

// Repeat the rounded subtraction, retaining a whole cycle on exact multiples.
function ECcycleReduce(var V: Double; Step, Limit: Double; Descending: Boolean): Boolean;
type
  TNumber = packed record
    case Boolean of
      False: (D: Double);
      True: (Bits: QWord);
  end;
const
  Fraction = QWord($000FFFFFFFFFFFFF);
var
  Prior, Current, Following, Bound: TNumber;
  Stride, Goal: QWord;
begin
  Bound.D := Limit;
  Current.D := V;
  while ECcyclePast(Current.D, Limit, Descending) do
  begin
    Prior := Current;
    Current.D := Prior.D - Step;
    if Current.D = Prior.D then Exit(False);
    if not ECcyclePast(Current.D, Limit, Descending) then Break;
    Following.D := Current.D - Step;
    if Following.D = Current.D then Exit(False);

    // Within one sign and exponent the spacing is fixed. After the first
    // step even a half-way tie starts on an even significand. Leave the
    // last step to the FPU in case the spacing changes at the boundary.
    if ((Prior.Bits xor Following.Bits) and not Fraction) <> 0 then Continue;
    if ((Bound.Bits xor Current.Bits) and not Fraction) = 0 then
      Goal := Bound.Bits
    else if Following.Bits < Current.Bits then
      Goal := Current.Bits and not Fraction
    else
      Goal := Current.Bits or Fraction;
    if Following.Bits < Current.Bits then
    begin
      Stride := Current.Bits - Following.Bits;
      if Goal < Current.Bits then
        Dec(Current.Bits, ((Current.Bits - Goal - 1) div Stride) * Stride);
    end
    else
    begin
      Stride := Following.Bits - Current.Bits;
      if Goal > Current.Bits then
        Inc(Current.Bits, ((Goal - Current.Bits - 1) div Stride) * Stride);
    end;
  end;
  V := Current.D;
  Result := True;
end;

{$I NativeCommunityPoly.inc}
{$I NativeCommunityBraid.inc}
{$I NativeCommunitySpin.inc}
{$I NativeCommunityMenger.inc}
{$I NativeCommunityExtras.inc}

const
  ExtraMath: array[0..16] of TNativeFormula = (
    (Name: '_BPolyCircleTransformV2'; DE: -1; Apply: ExtraBPolyCircleTransformV2;
     Digest: '73DB9C03ACB5573E6A767930D6EE0A6A9394730D5E838332C7369F7F631979C3'),
    (Name: '_BPolyCircleTransformV2_W'; DE: -1; Apply: ExtraBPolyCircleTransformV2_W;
     Digest: '661E449F8B77B3485063C91C2CE551AB875F839253AE567C5A2C8F78068E6718'),
    (Name: '_BPolygonFromCircleV2'; DE: -1; Apply: ExtraBPolygonFromCircleV2;
     Digest: '4068E27449D8F21ADDE3C6B235202118FFCA7C2BD07A63E81A7A665958E42B30'),
    (Name: '_BPolygonToCircleV2'; DE: -1; Apply: ExtraBPolygonToCircleV2;
     Digest: '3998A2113B7ADC644DC70F1CC66C1DD79FE869DE91C29B1443583EEF8071D0F7'),
    (Name: '_BT2_Transform2V2'; DE: -1; Apply: ExtraBT2_Transform2V2;
     Digest: '00B45E8DC45A83633B661EEAA2444F2B7FA6C43CC74C7AF411644F3AFDEF55A6'),
    (Name: '_BT3_Transform3V2'; DE: -1; Apply: ExtraBT3_Transform3V2;
     Digest: '5ED8D30F75C64615E92F55260F4A9BA63B25D00224508C96F676644430691E35'),
    (Name: '_BT4_Transform4V2'; DE: -1; Apply: ExtraBT4_Transform4V2;
     Digest: '4144AA7B01EF91C39781CF5A3DB64A032C35C2095482294B90A33330581D5FF7'),
    (Name: '_BTwistBraid_V3v2after'; DE: -1; Apply: ExtraBTwistBraid_V3v2after;
     Digest: '74EB17300A1CA6A4B9BBF75886697D92023D035E76A7214B42EA34C53FFBD07C'),
    (Name: '_BTwistBraid_V3v3'; DE: -1; Apply: ExtraBTwistBraid_V3v3;
     Digest: 'BCD6E4BB483D3FCCC28F814ABCBFF8960B2F9CB8917318692811FFFE0C91E188'),
    (Name: '_BTwistBraid_V4v0alpha'; DE: -1; Apply: ExtraBTwistBraid_V4v0alpha;
     Digest: '9F4D8011F169D1BA7739A4225B5BCA014AB328896F72E589FD49A94383F5E10F'),
    (Name: '_BSpinBobber_333'; DE: -1; Apply: ExtraBSpinBobber_333;
     Digest: '2FD49F1A54A44FDEA360377B33F7EDA66FD334AFFD7AA77DF53B1C05FF7EBC81'),
    (Name: '_BSpinBobber_333spintop'; DE: -1; Apply: ExtraBSpinBobber_333spintop;
     Digest: '3195A27FA71D2E45AA16C544E521194A4ED3D02C6569F22BAE8892D82843EBF3'),
    (Name: 'MengerIFS_B_2v0'; DE: 2; Apply: ExtraMengerIFS_B_2v0;
     Digest: '14FF2AEB058463CF87DFC97C6DCF2D78D4E3E637291B1E60F35048DB20E94541'),
    (Name: '_Bmod_FernTransform'; DE: -1; Apply: ExtraBmod_FernTransform;
     Digest: '17B5517D9DC1757FE8E84C20BE0CB5977CB72F4EB02ADEFD118C58E4E58A9B22'),
    (Name: 'Scap'; DE: 0; Apply: ExtraScap;
     Digest: '50F62C864C6773050191264ABD08632156172EC311A17BD7B7DB62C2CA491E6B'),
    (Name: 'SinAziTwoStage'; DE: 0; Apply: ExtraSinAziTwoStage;
     Digest: 'D58961F93E603640806D4A87859F20CA1C0913B8D9B386E8D0653C89E7D7182C'),
    (Name: '_AmazingRandom'; DE: 2; Apply: NativeAmazingBox;
     Digest: 'A3E18AD5FB97EAF275534D24E5B4BECE03110384940EDFA90B8FE93D3F2E06CE')
  );
