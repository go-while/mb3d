unit ThemeTracks;

{$mode delphi}

interface

uses
  Windows, ComCtrls, ThemeColors;

procedure PaintThemeTrack(Track: TTrackBar; DC: HDC;
  const Colors: TThemeColors; Hot: Boolean);

implementation

uses
  Types, Math, Graphics, CommCtrl;

procedure PaintThemeTrack(Track: TTrackBar; DC: HDC;
  const Colors: TThemeColors; Hot: Boolean);
const
  DCBrush = 18; // Win32 DC_BRUSH
var
  Client, Thumb, Channel: TRect;
  Vertical: Boolean;
  Saved, Scale, First, Last, Middle, Axis, Radius, Edge, ThumbWidth: Integer;
  Fill, Face, Outline, Grip, Mark: TColor;

  function Transposed(const R: TRect): TRect;
  begin
    Result := Rect(R.Top, R.Left, R.Bottom, R.Right);
  end;

  // Work along the horizontal axis throughout, including for vertical sliders.
  procedure Paint(R: TRect; Diameter: Integer; Ink: TColor);
  begin
    if (R.Left >= R.Right) or (R.Top >= R.Bottom) then Exit;
    if Vertical then R := Transposed(R);
    SetDCBrushColor(DC, ColorToRGB(Ink));
    if Diameter > 1 then
      Windows.RoundRect(DC, R.Left, R.Top, R.Right, R.Bottom, Diameter, Diameter)
    else
      Windows.Rectangle(DC, R.Left, R.Top, R.Right, R.Bottom);
  end;

  procedure Tick(X: Integer);
  begin
    if Track.TickMarks <> tmBottomRight then
      Paint(Rect(X, Thumb.Top - 4*Scale, X + Scale, Thumb.Top - Scale), 0, Mark);
    if Track.TickMarks <> tmTopLeft then
      Paint(Rect(X, Thumb.Bottom + Scale, X + Scale, Thumb.Bottom + 4*Scale), 0, Mark);
  end;

  procedure PaintTicks;
  var
    Values: PLongInt;
    I, Count: Integer;
  begin
    if (Track.TickStyle = tsNone) or (Last <= First) then Exit;
    Tick(First);
    Tick(Last);
    // GETTICPOS on Wine uses horizontal coordinates even for vertical bars.
    // GETPTICS excludes both endpoints. Omit crowded intermediate marks.
    Count := SendMessage(Track.Handle, TBM_GETNUMTICS, 0, 0) - 2;
    if (Count <= 0) or (Count > (Last - First) div (3*Scale)) or
       (Track.Max <= Track.Min) then Exit;
    Values := PLongInt(SendMessage(Track.Handle, TBM_GETPTICS, 0, 0));
    if Values = nil then Exit;
    for I := 1 to Count do
    begin
      Tick(First + MulDiv(Values^ - Track.Min, Last - First, Track.Max - Track.Min));
      Inc(Values);
    end;
  end;

begin
  Saved := SaveDC(DC);
  if Saved = 0 then Exit;
  try
    SelectObject(DC, GetStockObject(NULL_PEN));
    SelectObject(DC, GetStockObject(DCBrush));
    Vertical := Track.Orientation = trVertical;
    if not Windows.GetClientRect(Track.Handle, @Client) then Exit;
    SendMessage(Track.Handle, TBM_GETTHUMBRECT, 0, LPARAM(@Thumb));
    SendMessage(Track.Handle, TBM_GETCHANNELRECT, 0, LPARAM(@Channel));
    if Vertical then
    begin
      Client := Transposed(Client);
      Thumb := Transposed(Thumb);
      if Channel.Bottom - Channel.Top > Channel.Right - Channel.Left then
        Channel := Transposed(Channel);
    end;
    Paint(Client, 0, Colors.Panel);
    ThumbWidth := Thumb.Right - Thumb.Left;
    Edge := Min(ThumbWidth, Thumb.Bottom - Thumb.Top);
    if (Edge <= 0) or (Client.Bottom < 1) then Exit;
    Scale := Max(1, Track.Scale96ToFont(1));
    First := Channel.Left + ThumbWidth div 2;
    Last := Channel.Right - (ThumbWidth + 1) div 2;
    Middle := (Thumb.Left + Thumb.Right) div 2;
    Axis := (Thumb.Top + Thumb.Bottom) div 2;
    Radius := Min(Max(1, Client.Bottom div 2), Track.Scale96ToFont(2));
    Axis := EnsureRange(Axis, Radius, Max(Radius, Client.Bottom - Radius));

    Fill := Colors.Accent;
    Face := Colors.Accent;
    Outline := Colors.Surface;
    Grip := Colors.OnAccent;
    Mark := Colors.Muted;
    if not Track.IsEnabled then
    begin
      Fill := Colors.Muted;
      Face := Colors.Muted;
      Grip := Colors.Panel;
      Mark := Colors.Border;
    end
    else
    begin
      if Hot then Outline := Colors.Accent;
      if Track.Focused then Outline := Colors.Text;
      if Windows.GetCapture = Track.Handle then Face := Colors.Text;
    end;
    PaintTicks;
    Paint(Rect(First, Axis - Radius, Last + 1, Axis + Radius), 2*Radius, Colors.Border);
    Paint(Rect(First, Axis - Radius, Middle, Axis + Radius), 2*Radius, Fill);
    Paint(Thumb, Edge, Outline);
    if Edge > 2*Scale then Types.InflateRect(Thumb, -Scale, -Scale);
    Paint(Thumb, Edge - 2*Scale, Face);
    if Edge >= 5*Scale then
      Paint(Rect(Middle - Scale, Axis - Radius, Middle + Scale, Axis + Radius), 2*Scale, Grip);
  finally
    RestoreDC(DC, Saved);
  end;
end;

end.
