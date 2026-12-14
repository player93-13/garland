using Xunit;
using System.Net;
using System.Net.Sockets;
using VideoBroadcaster.Core;

namespace VideoBroadcaster.Tests;

public class UdpFrameSenderTests
{
    [Fact]
    public async Task SendAsync_DeliversDatagramToLoopback()
    {
        using UdpClient receiver = new(new IPEndPoint(IPAddress.Loopback, 0));
        int port = ((IPEndPoint)receiver.Client.LocalEndPoint!).Port;

        using UdpFrameSender sender = new();
        sender.Connect(new IPEndPoint(IPAddress.Loopback, port));

        byte[] frame = { 1, 2, 3, 4 };
        await sender.SendAsync(frame, CancellationToken.None);

        using CancellationTokenSource timeout = new(TimeSpan.FromSeconds(5));
        UdpReceiveResult received = await receiver.ReceiveAsync(timeout.Token);
        Assert.Equal(frame, received.Buffer);
    }

    [Fact]
    public async Task SendAsync_WhenDisconnectedIsNoOp()
    {
        using UdpFrameSender sender = new();
        await sender.SendAsync(new byte[] { 1 }, CancellationToken.None);
        Assert.False(sender.IsConnected);
    }
}
