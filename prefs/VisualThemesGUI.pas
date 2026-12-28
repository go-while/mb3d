unit VisualThemesGUI;

{$mode delphi}

interface

uses
  SysUtils, Classes, Graphics, Controls, Forms, StdCtrls, ExtCtrls;

type
  TVisualThemesFrm = class(TForm)
    SaveAndExitBtn: TButton;
    StylesCmb: TComboBox;
    Label1: TLabel;
    ScopeLabel: TLabel;
    PalettePreview: TPaintBox;
    DefaultThemeBtn: TButton;
    CancelBtn: TButton;
    procedure SaveAndExitBtnClick(Sender: TObject);
    procedure FormShow(Sender: TObject);
    procedure FormHide(Sender: TObject);
    procedure DefaultThemeBtnClick(Sender: TObject);
    procedure StylesCmbChange(Sender: TObject);
    procedure PalettePreviewPaint(Sender: TObject);
    procedure CancelBtnClick(Sender: TObject);
  public
    procedure ApplySavedTheme;
  end;

var
  VisualThemesFrm: TVisualThemesFrm;

implementation

{$R *.lfm}

uses
  Types, FileHandling, ThemeColors, ThemeEngine;

const
  ThemeSetting = 35; // VisualTheme in Mandelbulb3D.ini

function SavedTheme: Integer;
var
  I: Integer;
begin
  for I := 0 to ThemeCount - 1 do
    if SameText(IniVal[ThemeSetting], ThemeName(I)) then Exit(I);
  Result := 0; // Keep unknown names in the INI until the user saves a choice.
end;

procedure TVisualThemesFrm.ApplySavedTheme;
begin
  ApplyAppTheme(SavedTheme);
end;

procedure TVisualThemesFrm.SaveAndExitBtnClick(Sender: TObject);
var
  OldName: string;
begin
  if StylesCmb.ItemIndex < 0 then Exit;
  OldName := IniVal[ThemeSetting];
  IniVal[ThemeSetting] := ThemeName(StylesCmb.ItemIndex);
  try
    SaveIni(True);
  except
    IniVal[ThemeSetting] := OldName;
    raise;
  end;
  LoadIni;
  Close;
end;

procedure TVisualThemesFrm.StylesCmbChange(Sender: TObject);
begin
  if StylesCmb.ItemIndex < 0 then Exit;
  ApplyAppTheme(StylesCmb.ItemIndex);
  PalettePreview.Invalidate;
end;

procedure TVisualThemesFrm.PalettePreviewPaint(Sender: TObject);
var
  PreviewColors: TThemeColors;
  Swatches: array[0..5] of TColor;
  I, W, H: Integer;
begin
  if StylesCmb.ItemIndex < 0 then Exit;
  PreviewColors := GetThemeColors(StylesCmb.ItemIndex);
  Swatches[0] := PreviewColors.Field;
  Swatches[1] := PreviewColors.Surface;
  Swatches[2] := PreviewColors.Panel;
  Swatches[3] := PreviewColors.Accent;
  Swatches[4] := PreviewColors.Muted;
  Swatches[5] := PreviewColors.Text;

  W := PalettePreview.ClientWidth - 2;
  H := PalettePreview.ClientHeight - 2;
  with PalettePreview.Canvas do
  begin
    Brush.Color := PreviewColors.Border;
    FillRect(PalettePreview.ClientRect);
    for I := Low(Swatches) to High(Swatches) do
    begin
      Brush.Color := Swatches[I];
      FillRect(Types.Rect(1 + I * W div Length(Swatches), 1,
        1 + (I + 1) * W div Length(Swatches), 1 + H));
    end;
  end;
end;

procedure TVisualThemesFrm.CancelBtnClick(Sender: TObject);
begin
  Close;
end;

procedure TVisualThemesFrm.DefaultThemeBtnClick(Sender: TObject);
begin
  StylesCmb.ItemIndex := 0;
  StylesCmbChange(Sender);
end;

procedure TVisualThemesFrm.FormShow(Sender: TObject);
var
  I: Integer;
begin
  if StylesCmb.Items.Count = 0 then
    for I := 0 to ThemeCount - 1 do
      StylesCmb.Items.Add(ThemeName(I));
  StylesCmb.ItemIndex := SavedTheme;
  StylesCmbChange(Sender);
end;

procedure TVisualThemesFrm.FormHide(Sender: TObject);
begin
  // Cancel and the window close button discard the preview. Only Save
  // changes the INI setting, including when another form saves preferences.
  if not (csDestroying in ComponentState) then ApplySavedTheme;
end;

end.
