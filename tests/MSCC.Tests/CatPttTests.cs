using MSCC.Core.Protocol;
using Xunit;

namespace MSCC.Tests;

/// <summary>Remote CAT must not leave the radio keyed when the CAT program or the port goes away.</summary>
public class CatPttTests
{
    private readonly List<bool> _ptt = new();
    private KenwoodTs2000 Cat() => new() { SetPtt = _ptt.Add };

    [Fact]
    public void Port_closed_after_TX_unkeys_once()
    {
        var c = Cat();
        c.Handle("TX;");
        c.ReleasePtt("port closed");
        c.ReleasePtt("port closed");
        Assert.Equal(new[] { true, false }, _ptt);
        Assert.Equal('0', c.Handle("IF;")![28]);
    }

    [Fact]
    public void Port_closed_while_a_PTT_line_is_on_unkeys()
    {
        var c = Cat();
        c.SetLinePtt(true, "CTS");
        c.ReleasePtt("port closed");
        Assert.Equal(new[] { true, false }, _ptt);
    }

    [Fact]
    public void Port_closed_without_CAT_transmit_leaves_PTT_alone()
    {
        var c = Cat();
        c.ReleasePtt("port closed");
        Assert.Empty(_ptt);
        c.Handle("TX;");
        c.Handle("RX;");
        c.ReleasePtt("port closed");
        Assert.Equal(new[] { true, false }, _ptt);
    }

    [Fact]
    public void Program_gone_while_keyed_unkeys()
    {
        var c = Cat();
        c.SetProgramLine(true);
        c.Handle("TX;");
        c.SetProgramLine(true);
        Assert.Equal(new[] { true }, _ptt);
        c.SetProgramLine(false);
        c.SetProgramLine(false);
        Assert.Equal(new[] { true, false }, _ptt);
    }

    [Fact]
    public void Program_that_never_raises_the_line_can_still_transmit()
    {
        var c = Cat();
        c.SetProgramLine(false);
        c.Handle("TX;");
        c.SetProgramLine(false);
        Assert.Equal(new[] { true }, _ptt);
    }
}
