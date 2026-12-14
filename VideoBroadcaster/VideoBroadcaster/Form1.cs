using System.Globalization;
using System.Net;
using System.Net.Sockets;
using VideoBroadcaster.Core;

namespace VideoBroadcaster
{
    public partial class Form1 : Form
    {
        private const int width = 32 * 10;
        private const int height = 28 * 10;

        private readonly ScreenCapture _capture = new();
        private readonly UdpFrameSender _sender = new();
        private readonly FramePacer _pacer = new();
        private readonly byte[] _frameBytes = new byte[FrameConverter.FrameByteCount];

        private Rectangle _bounds = new(600, 0, width, height);
        private CancellationTokenSource? _cts;
        private int _frame;
        private int _totalFrames;

        private static string SettingsPath => Path.Combine(
            Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
            "VideoBroadcaster",
            "settings.json");

        public Form1()
        {
            InitializeComponent();
            pictureBox1.Width = width;
            pictureBox1.Height = height;
            ApplySettings(SettingsStore.Load(SettingsPath));

            // Кнопка добавлена кодом, а не в дизайнере: в правой колонке между
            // полем адреса и кнопкой connect было свободное место (y=164).
            Button selectRegionButton = new()
            {
                Text = "Выбрать область",
                Location = new Point(338, 164),
                Size = new Size(167, 23),
            };
            selectRegionButton.Click += SelectRegionButton_Click;
            Controls.Add(selectRegionButton);
        }

        private void SelectRegionButton_Click(object? sender, EventArgs e)
        {
            Rectangle virtualScreen = SystemInformation.VirtualScreen;
            using Bitmap screenshot = new(virtualScreen.Width, virtualScreen.Height);
            using (Graphics g = Graphics.FromImage(screenshot))
            {
                g.CopyFromScreen(virtualScreen.Location, Point.Empty, virtualScreen.Size);
            }

            using RegionSelectionForm selection = new(screenshot, virtualScreen);
            if (selection.ShowDialog(this) == DialogResult.OK)
            {
                _bounds = selection.SelectedBounds;
            }
        }

        private void ApplySettings(BroadcasterSettings settings)
        {
            textBox1.Text = settings.Address;
            _bounds = new Rectangle(settings.BoundsX, settings.BoundsY, settings.BoundsWidth, settings.BoundsHeight);
            trackBar1.Value = settings.Brightness;
            label10.Text = settings.Brightness.ToString(CultureInfo.InvariantCulture);
            checkBox3.Checked = settings.FlipHorizontally;
            chb_fpsLimit.Checked = settings.FpsLimitEnabled;
            tb_fpsLimit.Text = settings.FpsLimitText;
            // Порядок важен: обработчик checkBox2 выставляет checkBox1.Enabled.
            checkBox2.Checked = settings.PreviewEnabled;
            checkBox1.Checked = settings.PreviewShowResult;
        }

        private BroadcasterSettings CollectSettings() => new()
        {
            Address = textBox1.Text,
            BoundsX = _bounds.X,
            BoundsY = _bounds.Y,
            BoundsWidth = _bounds.Width,
            BoundsHeight = _bounds.Height,
            Brightness = trackBar1.Value,
            FlipHorizontally = checkBox3.Checked,
            FpsLimitEnabled = chb_fpsLimit.Checked,
            FpsLimitText = tb_fpsLimit.Text,
            PreviewEnabled = checkBox2.Checked,
            PreviewShowResult = checkBox1.Checked,
        };

        protected override void OnFormClosing(FormClosingEventArgs e)
        {
            try
            {
                SettingsStore.Save(SettingsPath, CollectSettings());
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
            {
                // Не падаем при закрытии, если настройки сохранить не удалось.
            }

            _cts?.Cancel();
            base.OnFormClosing(e);
        }

        private async Task DrawLoopAsync(CancellationToken cancellationToken)
        {
            using Bitmap screen = new(width, height);
            using Graphics grScreen = Graphics.FromImage(screen);
            grScreen.CompositingMode = System.Drawing.Drawing2D.CompositingMode.SourceCopy;
            grScreen.CompositingQuality = System.Drawing.Drawing2D.CompositingQuality.HighSpeed;
            grScreen.InterpolationMode = System.Drawing.Drawing2D.InterpolationMode.Low;
            grScreen.SmoothingMode = System.Drawing.Drawing2D.SmoothingMode.HighSpeed;
            grScreen.PixelOffsetMode = System.Drawing.Drawing2D.PixelOffsetMode.HighSpeed;

            try
            {
                while (!cancellationToken.IsCancellationRequested)
                {
                    _capture.CaptureInto(
                        _bounds,
                        _frameBytes,
                        flipHorizontally: checkBox3.Checked,
                        brightness: trackBar1.Value,
                        maxBrightness: trackBar1.Maximum);

                    try
                    {
                        // Отправляется текущий кадр; буфер можно переиспользовать,
                        // потому что отправка ожидается здесь же.
                        await _sender.SendAsync(_frameBytes, cancellationToken);
                    }
                    catch (SocketException ex)
                    {
                        _sender.Disconnect();
                        button2.Text = "connect";
                        MessageBox.Show(this, ex.Message, "Ошибка отправки", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                    }

                    if (checkBox2.Checked)
                    {
                        if (checkBox1.Checked)
                        {
                            grScreen.DrawImage(_capture.ResultBitmap, new Rectangle(0, 0, width, height), 0, 0, _capture.ResultBitmap.Width, _capture.ResultBitmap.Height, GraphicsUnit.Pixel, _capture.WrapAttributes);
                        }
                        else
                        {
                            grScreen.DrawImage(_capture.SourceBitmap, new Rectangle(0, 0, width, height), 0, 0, _capture.SourceBitmap.Width, _capture.SourceBitmap.Height, GraphicsUnit.Pixel, _capture.WrapAttributes);
                        }

                        pictureBox1.Image = screen;
                    }

                    _frame++;
                    _totalFrames++;

                    await _pacer.WaitAsync(ReadFpsLimit(), cancellationToken);
                }
            }
            catch (OperationCanceledException) when (cancellationToken.IsCancellationRequested)
            {
                // Нормальное завершение при закрытии формы.
            }
            finally
            {
                _capture.Dispose();
                _sender.Dispose();
                _pacer.Dispose();
            }
        }

        private int? ReadFpsLimit()
        {
            if (!chb_fpsLimit.Checked)
            {
                return null;
            }

            return int.TryParse(tb_fpsLimit.Text, NumberStyles.Integer, CultureInfo.InvariantCulture, out int limit)
                ? limit
                : null;
        }

        private void Form1_KeyDown(object sender, KeyEventArgs e)
        {
            switch (e.KeyCode)
            {
                case Keys.D:
                    _bounds = new Rectangle(_bounds.X + 1, _bounds.Y, _bounds.Width, _bounds.Height);
                    break;
                case Keys.A:
                    _bounds = new Rectangle(_bounds.X - 1, _bounds.Y, _bounds.Width, _bounds.Height);
                    break;
                case Keys.W:
                    _bounds = new Rectangle(_bounds.X, _bounds.Y - 1, _bounds.Width, _bounds.Height);
                    break;
                case Keys.S:
                    _bounds = new Rectangle(_bounds.X, _bounds.Y + 1, _bounds.Width, _bounds.Height);
                    break;
                case Keys.Add:
                    _bounds = new Rectangle(_bounds.X, _bounds.Y, (int)(_bounds.Width * 1.1), (int)(_bounds.Height * 1.1));
                    break;
                case Keys.Subtract:
                    if (_bounds.Width > 19)
                    {
                        _bounds = new Rectangle(_bounds.X, _bounds.Y, (int)(_bounds.Width * 0.9), (int)(_bounds.Height * 0.9));
                    }
                    break;

                default:
                    return;
            }
        }

        private void Form1_Shown(object sender, EventArgs e)
        {
            _cts = new CancellationTokenSource();
            _ = DrawLoopAsync(_cts.Token);
            _ = ShowFpsAsync(_cts.Token);
        }

        private async Task ShowFpsAsync(CancellationToken cancellationToken)
        {
            try
            {
                while (!cancellationToken.IsCancellationRequested)
                {
                    await Task.Delay(1000, cancellationToken);
                    label2.Text = _frame.ToString(CultureInfo.InvariantCulture);
                    _frame = 0;
                    label5.Text = _totalFrames.ToString(CultureInfo.InvariantCulture);
                }
            }
            catch (OperationCanceledException) when (cancellationToken.IsCancellationRequested)
            {
                // Нормальное завершение при закрытии формы.
            }
        }

        private void checkBox2_CheckedChanged(object sender, EventArgs e)
        {
            checkBox1.Enabled = checkBox2.Checked;
        }

        private void button2_Click(object sender, EventArgs e)
        {
            if (!_sender.IsConnected)
            {
                if (!UdpEndpointParser.TryParse(textBox1.Text, out IPEndPoint? endpoint, out string? error))
                {
                    MessageBox.Show(this, error, "Адрес устройства", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                    return;
                }

                _sender.Connect(endpoint!);
                button2.Text = "disconnect";
            }
            else
            {
                _sender.Disconnect();
                button2.Text = "connect";
            }
        }

        private void trackBar1_Scroll(object sender, EventArgs e)
        {
            label10.Text = trackBar1.Value.ToString(CultureInfo.InvariantCulture);
        }
    }
}
