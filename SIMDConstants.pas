unit SIMDConstants;

{$mode delphi}

interface

type
  TSIMDStorage = array[0..511] of Byte;

function InitSIMDConstants(var Storage: TSIMDStorage): Pointer;

implementation

// The i386 formulas copy 216 bytes starting at the aligned address.
// The smoothing factor immediately before the block is used separately.
function InitSIMDConstants(var Storage: TSIMDStorage): Pointer;
const
  Values: array[-1..26] of Double = (
    0.5, 0, 0, -2, 1e-100, 1, 1, -1, -1, 2, 2, 0, 0,
    -1, 2, 0.5, 3, 4, 5, 6, 7, 8, 10, 15, 21, 28, 35, 70);
var
  Base: PByte;
begin
  // Round down within the array, retaining the original 112..127 byte offset.
  Base := @Storage[127 - (PtrUInt(@Storage[127]) and 15)];
  Move(Values, (Base - 8)^, SizeOf(Values));
  PQWord(Base)^ := $7FFFFFFFFFFFFFFF;
  PQWord(Base + 8)^ := $7FFFFFFFFFFFFFFF;
  PQWord(Base + 80)^ := QWord(1) shl 63;
  PQWord(Base + 88)^ := QWord(1) shl 63;
  Result := Base;
end;

end.
