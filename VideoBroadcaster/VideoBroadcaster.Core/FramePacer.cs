namespace VideoBroadcaster.Core;

/// <summary>
/// Ритм отправки кадров. Заменяет прежнюю цепочку <c>Task.Delay</c> в цикле:
/// период задаётся периодическим таймером от момента его создания, поэтому
/// время обработки кадра не сдвигает ритм, а флаг «обогнали расписание»
/// таймер обрабатывает сам (пропущенный тик не накапливается очередью).
/// </summary>
public sealed class FramePacer : IDisposable
{
    private PeriodicTimer? _timer;
    private TimeSpan _period;

    /// <summary>
    /// Ждёт следующего тика. <paramref name="framesPerSecond"/> = null — без лимита
    /// (только уступка планировщику, чтобы не крутить цикл в единицу CPU).
    /// Значения меньше 1 трактуются как 1 кадр/с.
    /// </summary>
    public async Task WaitAsync(int? framesPerSecond, CancellationToken cancellationToken)
    {
        if (framesPerSecond is null)
        {
            await Task.Yield();
            return;
        }

        TimeSpan period = TimeSpan.FromMilliseconds(1000.0 / Math.Max(1, framesPerSecond.Value));
        if (_timer is null || _period != period)
        {
            _timer?.Dispose();
            _timer = new PeriodicTimer(period);
            _period = period;
        }

        await _timer.WaitForNextTickAsync(cancellationToken).ConfigureAwait(true);
    }

    public void Dispose()
    {
        _timer?.Dispose();
        _timer = null;
    }
}
