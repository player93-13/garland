using System.Net;
using System.Net.Sockets;

namespace VideoBroadcaster.Core;

/// <summary>
/// Отправка видеокадров одним UDP-датаграммой на точку прошивки.
/// Кадр текущий, не предыдущий: вызывающий код обязан дождаться
/// завершения отправки раньше, чем перезаписывать буфер кадра.
/// </summary>
public sealed class UdpFrameSender : IDisposable
{
    private readonly Socket _socket = new(AddressFamily.InterNetwork, SocketType.Dgram, ProtocolType.Udp);

    public IPEndPoint? Endpoint { get; private set; }

    public bool IsConnected => Endpoint is not null;

    public void Connect(IPEndPoint endpoint)
    {
        ArgumentNullException.ThrowIfNull(endpoint);
        Endpoint = endpoint;
    }

    public void Disconnect() => Endpoint = null;

    public async Task SendAsync(ReadOnlyMemory<byte> frame, CancellationToken cancellationToken = default)
    {
        if (Endpoint is null)
        {
            return;
        }

        await _socket
            .SendToAsync(frame, SocketFlags.None, Endpoint, cancellationToken)
            .ConfigureAwait(true);
    }

    public void Dispose() => _socket.Dispose();
}
