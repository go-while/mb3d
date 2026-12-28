unit VisualThemesGUI;

{$mode delphi}

interface

uses
  SysUtils, Classes, Graphics, Controls, Forms, StdCtrls;

type
  TVisualThemesFrm = class(TForm)
    SaveAndExitBtn: TButton;
    StylesCmb: TComboBox;
    Label1: TLabel;
    ScopeLabel: TLabel;
    DefaultThemeBtn: TButton;
    CancelBtn: TButton;
    procedure SaveAndExitBtnClick(Sender: TObject);
    procedure FormShow(Sender: TObject);
    procedure FormHide(Sender: TObject);
    procedure DefaultThemeBtnClick(Sender: TObject);
    procedure StylesCmbChange(Sender: TObject);
    procedure CancelBtnClick(Sender: TObject);
  private
    FSurfaces: array of record
      Control: TControl;
      Color: TColor;
      ParentColor: Boolean;
    end;
    FTheme: Integer;
    procedure RememberSurface(C: TControl);
    procedure ApplyTheme(Index: Integer);
  protected
    procedure Notification(AComponent: TComponent; Operation: TOperation); override;
  public
    procedure ApplySavedTheme;
  end;

var
  VisualThemesFrm: TVisualThemesFrm;

implementation

{$R *.lfm}

uses
  ExtCtrls, ComCtrls, FileHandling;

const
  ThemeSetting = 35; // VisualTheme in Mandelbulb3D.ini
  // LCL keeps native widget styling. Tint only the application backgrounds.
  // Choose the light or dark variant to contrast with the system text color.
  Palettes: array[0..4] of record
    Name: string;
    Light, Dark: TColor;
  end = (
    (Name: 'Default (System)'; Light: clBtnFace; Dark: clBtnFace),
    (Name: 'Ocean';     Light: $00F9E4CD; Dark: $00463520),
    (Name: 'Meadow';    Light: $00D8EDD7; Dark: $00303E22),
    (Name: 'Sandstone'; Light: $00CDE6F7; Dark: $00243547),
    (Name: 'Lavender';  Light: $00F7DDF0; Dark: $00452C3C)
  );

type
  TSurfaceControl = class(TControl); // access protected ParentColor

function SavedTheme: Integer;
var
  I: Integer;
begin
  for I := Low(Palettes) to High(Palettes) do
    if SameText(IniVal[ThemeSetting], Palettes[I].Name) then Exit(I);
  Result := 0; // Older Delphi theme names have no LCL equivalent.
end;

procedure TVisualThemesFrm.RememberSurface(C: TControl);
var
  I: Integer;
begin
  if (C.Color <> clBtnFace) and (C.Color <> clDefault) then Exit;
  I := Length(FSurfaces);
  SetLength(FSurfaces, I + 1);
  FSurfaces[I].Control := C;
  FSurfaces[I].Color := C.Color;
  FSurfaces[I].ParentColor := TSurfaceControl(C).ParentColor;
  if C <> Self then C.FreeNotification(Self);
end;

procedure TVisualThemesFrm.Notification(AComponent: TComponent; Operation: TOperation);
var
  I: Integer;
begin
  inherited Notification(AComponent, Operation);
  if Operation = opRemove then
    for I := 0 to High(FSurfaces) do
      if FSurfaces[I].Control = AComponent then FSurfaces[I].Control := nil;
end;

procedure TVisualThemesFrm.ApplyTheme(Index: Integer);
var
  I, J: Integer;
  Form: TForm;
  C: TControl;
  Ink, Background: TColor;
begin
  if (Index < 0) or (Index > High(Palettes)) or (Index = FTheme) then Exit;
  // Record system colors before changing any parent. Exclude custom paint
  // surfaces, edits, swatches, status messages and all rendered images.
  if Length(FSurfaces) = 0 then
    for I := 0 to Screen.FormCount - 1 do
    begin
      Form := Screen.Forms[I];
      if (Form.Owner <> Application) or Assigned(Form.OnPaint) then Continue;
      RememberSurface(Form);
      for J := 0 to Form.ComponentCount - 1 do
        if (Form.Components[J].ClassType = TPanel) or
           (Form.Components[J].ClassType = TTabControl) or
           (Form.Components[J].ClassType = TTabSheet) then
          RememberSurface(TControl(Form.Components[J]));
    end;

  Ink := ColorToRGB(clWindowText);
  if 299 * (Ink and $FF) + 587 * ((Ink shr 8) and $FF) +
     114 * ((Ink shr 16) and $FF) < 128000 then
    Background := Palettes[Index].Light
  else
    Background := Palettes[Index].Dark;
  for I := 0 to High(FSurfaces) do
  begin
    C := FSurfaces[I].Control;
    if C = nil then Continue;
    if Index = 0 then
    begin
      C.Color := FSurfaces[I].Color;
      TSurfaceControl(C).ParentColor := FSurfaces[I].ParentColor;
    end
    else
      C.Color := Background;
  end;
  FTheme := Index;
end;

procedure TVisualThemesFrm.ApplySavedTheme;
begin
  ApplyTheme(SavedTheme);
end;

procedure TVisualThemesFrm.SaveAndExitBtnClick(Sender: TObject);
var
  OldName: string;
begin
  if StylesCmb.ItemIndex < 0 then Exit;
  OldName := IniVal[ThemeSetting];
  IniVal[ThemeSetting] := Palettes[StylesCmb.ItemIndex].Name;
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
  ApplyTheme(StylesCmb.ItemIndex);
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
    for I := Low(Palettes) to High(Palettes) do
      StylesCmb.Items.Add(Palettes[I].Name);
  StylesCmb.ItemIndex := SavedTheme;
  ApplySavedTheme;
end;

procedure TVisualThemesFrm.FormHide(Sender: TObject);
begin
  // Cancel and the window close button discard the preview. Only Save
  // changes the INI setting, including when another form saves preferences.
  if not (csDestroying in ComponentState) then ApplySavedTheme;
end;

end.
