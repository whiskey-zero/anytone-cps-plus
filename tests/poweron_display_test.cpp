// Regression test: both D878UVII power-on display lines must survive encoding.
#include <QCoreApplication>
#include <QByteArray>
#include <cstdio>

#include "memory/optional_settings.h"

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    Anytone::OptionalSettings source;
    source.poweron_display_1 = QByteArray("LINE ONE").leftJustified(14, '\0', true);
    source.poweron_display_2 = QByteArray("LINE TWO").leftJustified(14, '\0', true);
    source.poweron_password_char = QStringLiteral("PASS");
    source.default_startup_channel = 1;
    source.startup_zone_a = 2;
    source.startup_zone_b = 3;
    source.startup_channel_a = 4;
    source.startup_channel_b = 5;

    QByteArray data_2500000(0x1000, 0);
    QByteArray data_2500600(0x100, 0);
    QByteArray data_2501280(0x100, 0);
    QByteArray data_2501400(0x100, 0);
    source.encode_D878UVII(data_2500000, data_2500600, data_2501280, data_2501400);

    Anytone::OptionalSettings decoded;
    decoded.decode_D878UVII(data_2500000, data_2500600, data_2501280, data_2501400);

    const bool line1_ok = decoded.poweron_display_1 == source.poweron_display_1;
    const bool line2_ok = decoded.poweron_display_2 == source.poweron_display_2;
    const bool password_ok = decoded.poweron_password_char == source.poweron_password_char;
    const bool offsets_ok = data_2500600.mid(0x10, 8) == QByteArray("LINE TWO") &&
                            data_2500600.mid(0x20, 4) == QByteArray("PASS");

    const bool startup_ok =
        decoded.default_startup_channel == source.default_startup_channel &&
        decoded.startup_zone_a == source.startup_zone_a &&
        decoded.startup_zone_b == source.startup_zone_b &&
        decoded.startup_channel_a == source.startup_channel_a &&
        decoded.startup_channel_b == source.startup_channel_b;

    const bool startup_offsets_ok =
        static_cast<uint8_t>(data_2500000.at(0xd7)) == 1 &&
        static_cast<uint8_t>(data_2500000.at(0xd8)) == 2 &&
        static_cast<uint8_t>(data_2500000.at(0xd9)) == 3 &&
        static_cast<uint8_t>(data_2500000.at(0xda)) == 4 &&
        static_cast<uint8_t>(data_2500000.at(0xdb)) == 5;

    std::printf("line1=%d line2=%d password=%d offsets=%d startup=%d startup_offsets=%d\n",
                int(line1_ok), int(line2_ok), int(password_ok), int(offsets_ok),
                int(startup_ok), int(startup_offsets_ok));
    if(!(line1_ok && line2_ok && password_ok && offsets_ok && startup_ok && startup_offsets_ok))
        std::printf("poweron-display-test: FAIL\n");
    else
        std::printf("poweron-display-test: PASS\n");

    return (line1_ok && line2_ok && password_ok && offsets_ok && startup_ok && startup_offsets_ok) ? 0 : 1;
}
