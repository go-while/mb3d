unit ThemeColors;

{$mode delphi}

interface

uses Graphics;

type
  TThemeColors = record
    Surface, Panel, Field, Text, Muted, Border, Accent, Hover, Pressed, OnAccent: TColor;
  end;

const
  ThemeCount = 8;

function ThemeName(Index: Integer): string;
function GetThemeColors(Index: Integer): TThemeColors;

implementation

// These names are also the persisted VisualTheme values from the INI file.
const
  Names: array[0..ThemeCount - 1] of string =
    ('Default (System)', 'Ocean', 'Meadow', 'Sandstone', 'Lavender', 'Graphite',
     'Glossy', 'Carbon');
  // LCL colors are BGR. The last two schemes have light ink on dark surfaces.
  Schemes: array[0..ThemeCount - 1] of TThemeColors = (
    (Surface: clBtnFace; Panel: clBtnFace; Field: clWindow; Text: clWindowText;
     Muted: clGrayText; Border: clBtnShadow; Accent: clHighlight; Hover: clBtnHighlight;
     Pressed: clBtnShadow; OnAccent: clHighlightText),
    // Ocean
    (Surface: $00F2EADC; Panel: $00FBF6ED; Field: $00FFFDFB; Text: $004C3715;
     Muted: $007E6B50; Border: $00A99778; Accent: $009E6B00; Hover: $00F8E8CC;
     Pressed: $00EFD6A9; OnAccent: clWhite),
    // Meadow
    (Surface: $00E3ECDC; Panel: $00F1F8EE; Field: $00FBFEFB; Text: $00353E18;
     Muted: $005B6A46; Border: $008A9977; Accent: $004E6708; Hover: $00DAEBC6;
     Pressed: $00BDD6A5; OnAccent: clWhite),
    // Sandstone
    (Surface: $00D7E7F2; Panel: $00EBF5FB; Field: $00F8FDFF; Text: $0021324E;
     Muted: $00425975; Border: $006D8BA8; Accent: $001D4593; Hover: $00C4E1F8;
     Pressed: $009DC5EC; OnAccent: clWhite),
    // Lavender
    (Surface: $00F4E4E8; Panel: $00FCF2F5; Field: $00FFFBFD; Text: $00552C36;
     Muted: $0084606C; Border: $00B08C97; Accent: $00A64369; Hover: $00FBD7E4;
     Pressed: $00EFB9CD; OnAccent: clWhite),
    // Graphite
    (Surface: $00E4DDD7; Panel: $00F5F1EE; Field: $00FDFBFA; Text: $0038271C;
     Muted: $00766152; Border: $00978374; Accent: $00664735; Hover: $00F0E0D4;
     Pressed: $00DFC5B3; OnAccent: clWhite),
    // Glossy
    (Surface: $00262626; Panel: $00313131; Field: $00191919; Text: $00F2F2F2;
     Muted: $00B7B7B7; Border: $007D7D7D; Accent: $00CCDB36; Hover: $005C5944;
     Pressed: $0067622B; OnAccent: $001A1A1A),
    // Carbon
    (Surface: $00323232; Panel: $00393939; Field: $001B1B1B; Text: $00EFEFEF;
     Muted: $00B8B8B8; Border: $00828282; Accent: $00FFB565; Hover: $005E5044;
     Pressed: $00785B3B; OnAccent: $00141414));

function ThemeName(Index: Integer): string;
begin
  if (Index < 0) or (Index >= ThemeCount) then Index := 0;
  Result := Names[Index];
end;

function GetThemeColors(Index: Integer): TThemeColors;
begin
  if (Index < 0) or (Index >= ThemeCount) then Index := 0;
  Result := Schemes[Index];
end;

end.
