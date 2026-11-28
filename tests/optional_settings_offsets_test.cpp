// Regression test: the D878UVII volume bar is decoded from 0x2500000+0x47.
// Encoding it to 0x2501400+0x47 clears the setting and hides the volume display.
#include <QByteArray>
#include <QCoreApplication>
#include <cstdio>

#include "memory/optional_settings.h"

namespace {
    bool check(bool condition, const char *message)
    {
        if(!condition) std::printf("optional-offsets-test: FAIL: %s\n", message);
        return condition;
    }
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    bool ok = true;

    Anytone::OptionalSettings source;
    source.volume_bar = 1;

    QByteArray d2500000(0x100, 0);
    QByteArray d2500600(0x100, 0);
    QByteArray d2501280(0x100, 0);
    QByteArray d2501400(0x100, 0);
    source.encode_D878UVII(d2500000, d2500600, d2501280, d2501400);

    ok &= check(static_cast<uint8_t>(d2500000.at(0x47)) == source.volume_bar,
                "D878 volume bar encoded at 0x2500000+0x47");
    ok &= check(d2501400.at(0x47) == 0,
                "D878 0x2501400+0x47 not clobbered");

    Anytone::OptionalSettings decoded878;
    decoded878.decode_D878UVII(d2500000, d2500600, d2501280, d2501400);
    ok &= check(decoded878.volume_bar == source.volume_bar,
                "D878 volume bar survives encode/decode");

    QByteArray d3500000(0x200, 0);
    QByteArray d3500900(0x60, 0);
    QByteArray d3501280(0x30, 0);
    source.encode_D890UV(d3500000, d3500900, d3501280);

    ok &= check(static_cast<uint8_t>(d3500000.at(0x47)) == source.volume_bar,
                "D890 volume bar encoded at 0x3500000+0x47");

    Anytone::OptionalSettings decoded890;
    decoded890.decode_D890UV(d3500000, d3500900, d3501280);
    ok &= check(decoded890.volume_bar == source.volume_bar,
                "D890 volume bar survives encode/decode");

    std::printf("optional-offsets-test: %s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
