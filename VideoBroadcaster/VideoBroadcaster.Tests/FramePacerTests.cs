using Xunit;
using VideoBroadcaster.Core;

namespace VideoBroadcaster.Tests;

public class FramePacerTests
{
    [Fact]
    public async Task WaitAsync_UnlimitedReturnsImmediately()
    {
        using FramePacer pacer = new();
        Task wait = pacer.WaitAsync(null, CancellationToken.None);
        Task done = await Task.WhenAny(wait, Task.Delay(TimeSpan.FromSeconds(2)));
        Assert.Same(wait, done);
    }

    [Fact]
    public async Task WaitAsync_PreCancelledTokenThrows()
    {
        using FramePacer pacer = new();
        using CancellationTokenSource cts = new();
        cts.Cancel();
        await Assert.ThrowsAnyAsync<OperationCanceledException>(
            () => pacer.WaitAsync(25, cts.Token));
    }

    [Fact]
    public async Task WaitAsync_FpsChangeDoesNotThrow()
    {
        using FramePacer pacer = new();
        await pacer.WaitAsync(1000, CancellationToken.None);
        await pacer.WaitAsync(500, CancellationToken.None);
        await pacer.WaitAsync(null, CancellationToken.None);
    }
}
