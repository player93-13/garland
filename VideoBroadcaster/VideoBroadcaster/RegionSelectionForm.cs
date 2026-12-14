namespace VideoBroadcaster;

/// <summary>
/// Одноразовый выбор области захвата: поверх снимка всего виртуального
/// экрана тянется прямоугольник. Форма живёт только на время выбора,
/// поэтому сама в кадр захвата не попадает. Снимок принадлежит вызывающему.
/// </summary>
internal sealed class RegionSelectionForm : Form
{
    private const int MinSelectionSize = 10;

    private readonly Bitmap _screenshot;
    private readonly Rectangle _virtualScreen;
    private Point _start;
    private Point _current;
    private bool _dragging;

    public RegionSelectionForm(Bitmap screenshot, Rectangle virtualScreen)
    {
        _screenshot = screenshot;
        _virtualScreen = virtualScreen;

        FormBorderStyle = FormBorderStyle.None;
        StartPosition = FormStartPosition.Manual;
        Location = virtualScreen.Location;
        Size = virtualScreen.Size;
        TopMost = true;
        ShowInTaskbar = false;
        DoubleBuffered = true;
        Cursor = Cursors.Cross;
        KeyPreview = true;
    }

    /// <summary>Выбранная область в экранных координатах (с учётом начала виртуального экрана).</summary>
    public Rectangle SelectedBounds { get; private set; }

    private Rectangle Selection => Rectangle.FromLTRB(
        Math.Min(_start.X, _current.X),
        Math.Min(_start.Y, _current.Y),
        Math.Max(_start.X, _current.X),
        Math.Max(_start.Y, _current.Y));

    protected override void OnPaint(PaintEventArgs e)
    {
        Graphics g = e.Graphics;
        g.DrawImage(_screenshot, Point.Empty);

        using SolidBrush dimBrush = new(Color.FromArgb(110, 0, 0, 0));
        g.FillRectangle(dimBrush, ClientRectangle);

        if (_dragging)
        {
            Rectangle selection = Selection;
            if (selection.Width > 0 && selection.Height > 0)
            {
                using Region clip = new(selection);
                Region previous = g.Clip;
                g.Clip = clip;
                g.DrawImage(_screenshot, Point.Empty);
                g.Clip = previous;

                using Pen borderPen = new(Color.Lime, 2);
                g.DrawRectangle(borderPen, selection);

                string text = $"{selection.Width} × {selection.Height}";
                using Font font = new("Segoe UI", 10);
                SizeF textSize = g.MeasureString(text, font);
                using SolidBrush textBackBrush = new(Color.Black);
                g.FillRectangle(textBackBrush, selection.X + 6, selection.Y + 6, textSize.Width + 8, textSize.Height + 4);
                using SolidBrush textBrush = new(Color.White);
                g.DrawString(text, font, textBrush, selection.X + 10, selection.Y + 8);
            }
        }
        else
        {
            using Font font = new("Segoe UI", 12);
            using SolidBrush textBackBrush = new(Color.Black);
            string hint = "Выделите область захвата мышью. Esc — отмена.";
            SizeF textSize = g.MeasureString(hint, font);
            g.FillRectangle(textBackBrush, 16, 16, textSize.Width + 16, textSize.Height + 8);
            using SolidBrush textBrush = new(Color.White);
            g.DrawString(hint, font, textBrush, 24, 20);
        }
    }

    protected override void OnMouseDown(MouseEventArgs e)
    {
        if (e.Button == MouseButtons.Left)
        {
            _start = e.Location;
            _current = e.Location;
            _dragging = true;
            Invalidate();
        }

        base.OnMouseDown(e);
    }

    protected override void OnMouseMove(MouseEventArgs e)
    {
        if (_dragging)
        {
            _current = e.Location;
            Invalidate();
        }

        base.OnMouseMove(e);
    }

    protected override void OnMouseUp(MouseEventArgs e)
    {
        if (e.Button == MouseButtons.Left && _dragging)
        {
            _dragging = false;
            Rectangle selection = Selection;
            if (selection.Width >= MinSelectionSize && selection.Height >= MinSelectionSize)
            {
                SelectedBounds = new Rectangle(
                    _virtualScreen.X + selection.X,
                    _virtualScreen.Y + selection.Y,
                    selection.Width,
                    selection.Height);
                DialogResult = DialogResult.OK;
            }
            else
            {
                DialogResult = DialogResult.Cancel;
            }

            Close();
        }

        base.OnMouseUp(e);
    }

    protected override void OnKeyDown(KeyEventArgs e)
    {
        if (e.KeyCode == Keys.Escape)
        {
            DialogResult = DialogResult.Cancel;
            Close();
        }

        base.OnKeyDown(e);
    }
}
