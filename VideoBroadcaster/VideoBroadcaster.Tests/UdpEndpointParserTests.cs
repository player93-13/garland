using Xunit;
using System.Net;
using VideoBroadcaster.Core;

namespace VideoBroadcaster.Tests;

public class UdpEndpointParserTests
{
    [Fact]
    public void TryParse_IpOnlyUsesFirmwareDefaultPort()
    {
        Assert.True(UdpEndpointParser.TryParse("192.168.1.10", out IPEndPoint? ep, out string? error));
        Assert.Null(error);
        Assert.Equal(IPAddress.Parse("192.168.1.10"), ep!.Address);
        Assert.Equal(3265, ep.Port);
    }

    [Fact]
    public void TryParse_IpWithPort()
    {
        Assert.True(UdpEndpointParser.TryParse("10.0.0.2:5000", out IPEndPoint? ep, out _));
        Assert.Equal(5000, ep!.Port);
    }

    [Fact]
    public void TryParse_TrimsSpaces()
    {
        Assert.True(UdpEndpointParser.TryParse("  10.0.0.2 : 5001 ", out IPEndPoint? ep, out _));
        Assert.Equal(IPAddress.Parse("10.0.0.2"), ep!.Address);
        Assert.Equal(5001, ep.Port);
    }

    [Theory]
    [InlineData(null)]
    [InlineData("")]
    [InlineData("   ")]
    [InlineData("999.1.1.1")]
    [InlineData("РЅРµ-ip")]
    [InlineData(":3265")]
    [InlineData("1.2.3.4:")]
    [InlineData("1.2.3.4:abc")]
    [InlineData("1.2.3.4:0")]
    [InlineData("1.2.3.4:65536")]
    [InlineData("1.2.3.4:3265:extra")]
    public void TryParse_RejectsInvalid(string? text)
    {
        Assert.False(UdpEndpointParser.TryParse(text, out IPEndPoint? ep, out string? error));
        Assert.Null(ep);
        Assert.False(string.IsNullOrWhiteSpace(error));
    }
}
