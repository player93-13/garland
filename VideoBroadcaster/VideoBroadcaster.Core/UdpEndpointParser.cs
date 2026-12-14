using System.Globalization;
using System.Net;

namespace VideoBroadcaster.Core;

/// <summary>
/// Разбор строки адреса из UI: "IP" или "IP:порт".
/// Имена хостов не поддерживаются — нужен именно IP, как и раньше.
/// </summary>
public static class UdpEndpointParser
{
    /// <summary>
    /// Порт приёма видеокадра в прошивке (espAll/src/web.cpp: udp.listen(3265)).
    /// Раньше без явного порта подставлялся 80, что было молчаливой ошибкой.
    /// </summary>
    public const int DefaultPort = 3265;

    public static bool TryParse(string? text, out IPEndPoint? endpoint, out string? error)
    {
        endpoint = null;
        error = null;

        if (string.IsNullOrWhiteSpace(text))
        {
            error = "Адрес пуст. Укажите IP устройства, например 192.168.1.10.";
            return false;
        }

        string[] parts = text.Trim().Split(':');
        if (parts.Length > 2)
        {
            error = $"Некорректный адрес \"{text}\". Ожидается формат IP или IP:порт.";
            return false;
        }

        if (!IPAddress.TryParse(parts[0].Trim(), out IPAddress? address))
        {
            error = $"Некорректный IP-адрес \"{parts[0].Trim()}\".";
            return false;
        }

        int port = DefaultPort;
        if (parts.Length == 2
            && (!int.TryParse(parts[1].Trim(), NumberStyles.Integer, CultureInfo.InvariantCulture, out port)
                || port < 1
                || port > 65535))
        {
            error = $"Некорректный порт \"{parts[1].Trim()}\". Допустимо 1..65535.";
            return false;
        }

        endpoint = new IPEndPoint(address, port);
        return true;
    }
}
