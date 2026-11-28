// Checks that every setting decoded from a radio image is encoded back to the same offset.
//
// A read-modify-write bug such as "decode offset A, encode offset B" is invisible to the
// .atd XML round trip: both images are encoded with the same wrong offset. This test adds one
// more hop: decode a random image, encode it into a blank image, decode that image, encode it
// into a second blank image, and require the two encoded images to be identical.
//
// Usage: offset-symmetry-test [seeds]

#include <QByteArray>
#include <QCoreApplication>
#include <QFile>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <random>
#include <utility>
#include <vector>

#include "device.h"
#include "utils.h"

using namespace Anytone;

namespace {
    constexpr int kImageSize = 0x8000000;

    class MemDevice : public Device {
    public:
        explicit MemDevice(QString id)
            : image(kImageSize, char(0xff)), device_id(std::move(id))
        {
        }

        QByteArray image;

        QByteArray readMemoryAddress(int address, int length) override
        {
            if(address < 0 || length <= 0 || address >= image.size())
                return QByteArray(length, char(0xff));
            return image.mid(address, length);
        }

        void writeMemoryAddress(int address, QByteArray data) override
        {
            if(address < 0 || data.isEmpty())
                return;
            const qsizetype end = static_cast<qsizetype>(address) + data.size();
            if(end > image.size())
                image.append(QByteArray(end - image.size(), char(0xff)));
            image.replace(address, data.size(), data);
        }

        std::vector<QString> readDeviceInfo() override
        {
            return {device_id, QStringLiteral("V101")};
        }

    private:
        QString device_id;
    };

    // A random image would reference roaming channels that are not enabled in the set bitmap.
    // The first write drops those references and the second write compacts the remainder, which
    // is normalisation rather than an offset bug. Build a self-consistent roaming zone table.
    void normalizeRoamingZones(QByteArray &image, std::mt19937 &rng)
    {
        const auto *map = Anytone::Memory::Map();
        if(!map) return;

        constexpr int kSetBytes = 0x10;
        constexpr int kZoneCount = 64;
        constexpr int kChannelListBytes = 0x40;

        std::vector<int> enabled;
        for(int byteIndex = 0; byteIndex < kSetBytes; ++byteIndex){
            const quint8 bits = static_cast<quint8>(
                image.at(map->RoamingChannelSet + byteIndex));
            for(int bit = 0; bit < 8; ++bit){
                if(Bit::test(bits, bit)) enabled.push_back(byteIndex * 8 + bit);
            }
        }
        if(enabled.empty()) return;

        QByteArray zoneSet(kSetBytes, char(0));
        const int maxChannels = std::min<int>(enabled.size(), kChannelListBytes);
        for(int i = 0; i < kZoneCount; ++i){
            const int address = map->RoamingZoneData + (i * map->RoamingZoneDataOffset);
            if(address + map->RoamingZoneDataLength > image.size()) continue;
            const int count = 1 + static_cast<int>(rng() % static_cast<uint32_t>(maxChannels));
            for(int pos = 0; pos < kChannelListBytes; ++pos){
                image[address + pos] = pos < count
                    ? static_cast<char>(enabled[rng() % enabled.size()])
                    : char(0xff);
            }
            Bit::set(reinterpret_cast<std::uint8_t *>(zoneSet.data()) + (i / 8), i % 8);
        }
        image.replace(map->RoamingZoneSet, zoneSet.size(), zoneSet);
    }

    // Like roaming zones, AM zones need valid channel references and an in-range A-channel;
    // otherwise the first write normalises them and the second write compares the normalised
    // values instead of the decoded offsets.
    void normalizeAmZones(QByteArray &image, RadioModel model)
    {
        if(model != RadioModel::D890UV_FW103) return;
        const auto *map = Anytone::Memory::Map();
        if(!map || !map->AmZoneSet) return;

        constexpr int kZoneCount = 16;
        QByteArray zoneSet(0x10, char(0xff));
        image.replace(map->AmZoneSet, zoneSet.size(), zoneSet);

        for(int i = 0; i < kZoneCount; ++i){
            const int address = map->AmZoneData + (i * map->AmZoneDataStride);
            if(address + map->AmZoneDataLength > image.size()) continue;
            for(int pos = 0x22; pos < 0x62; ++pos)
                image[address + pos] = char(0xff);
            image[address + 0x22] = char(0);
            image[address + 0x23] = char(0);

            image.replace(map->AmZoneAChannel + (i * 2), 2, QByteArray(2, char(0)));

            const int scanAddress = map->AmZoneScan + (i * 0x10);
            QByteArray scan(0x10, char(0));
            scan[0] = char(1);
            image.replace(scanAddress, scan.size(), scan);
        }
    }

    QByteArray randomImage(std::mt19937 &rng, RadioModel model)
    {
        if(const char *path = std::getenv("OS_ATD")){
            QFile file(QString::fromLocal8Bit(path));
            if(file.open(QIODevice::ReadOnly)){
                QByteArray image(kImageSize, char(0xff));
                const QByteArray bytes = file.readAll();
                if(bytes.size() <= image.size())
                    image.replace(0, bytes.size(), bytes);
                return image;
            }
        }
        QByteArray image(kImageSize, char(0));
        // Decimal digits keep narrow strings valid and ensure fields that are decoded as a
        // hex string followed by QString::toInt() remain non-zero. D890 names are UTF-16LE,
        // so every other byte must be a null high byte.
        const bool wide_strings = model == RadioModel::D890UV_FW103;
        for(int i = 0; i < image.size(); ++i){
            if(wide_strings && (i % 2) == 1)
                continue;
            image[i] = char('0' + rng() % 10);
        }
        normalizeRoamingZones(image, rng);
        normalizeAmZones(image, model);
        return image;
    }

    void reportOffsets(const std::map<QString, std::map<qsizetype, int>> &unstable)
    {
        for(const auto &[name, offsets] : unstable){
            if(offsets.empty())
                continue;
            std::printf("offset-symmetry-test: %s: %d unstable offsets\n",
                        name.toLocal8Bit().constData(), static_cast<int>(offsets.size()));
            qsizetype start = -1;
            qsizetype previous = -2;
            for(const auto &[offset, count] : offsets){
                (void)count;
                if(offset != previous + 1){
                    if(start >= 0)
                        std::printf("   0x%llx-0x%llx\n",
                                    static_cast<unsigned long long>(start),
                                    static_cast<unsigned long long>(previous));
                    start = offset;
                }
                previous = offset;
            }
            if(start >= 0)
                std::printf("   0x%llx-0x%llx\n",
                            static_cast<unsigned long long>(start),
                            static_cast<unsigned long long>(previous));
        }
    }
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    const int seeds = argc > 1 ? QString::fromLocal8Bit(argv[1]).toInt() : 3;
    if(seeds < 1){
        std::printf("usage: offset-symmetry-test [seeds]\n");
        return 2;
    }

    const std::pair<RadioModel, QString> models[] = {
        {RadioModel::D878UVII_FW400, QStringLiteral("D878UVII")},
        {RadioModel::D890UV_FW103, QStringLiteral("D890UV")},
    };

    int failed_seeds = 0;
    std::map<QString, std::map<qsizetype, int>> unstable;

    for(const auto &[model, name] : models){
        for(int seed = 1; seed <= seeds; ++seed){
            std::mt19937 rng(static_cast<uint32_t>(seed) * 7919u);

            Memory::radio_model = model;
            Memory::init();
            MemDevice source(QStringLiteral("ID878UV2"));
            source.image = randomImage(rng, model);
            source.readOtherData();
            Memory::linkReferences();

            MemDevice written(QStringLiteral("ID878UV2"));
            written.writeOtherData();

            Memory::init();
            MemDevice reread(QStringLiteral("ID878UV2"));
            reread.image = written.image;
            reread.readOtherData();
            Memory::linkReferences();

            MemDevice rewritten(QStringLiteral("ID878UV2"));
            rewritten.writeOtherData();

            const qsizetype limit = std::min(written.image.size(), rewritten.image.size());
            int differences = 0;
            for(qsizetype i = 0; i < limit; ++i){
                if(written.image.at(i) == rewritten.image.at(i))
                    continue;
                ++unstable[name][i];
                ++differences;
                if(seed == 1 && differences == 1 && std::getenv("OS_DEBUG")){
                    const qsizetype base = i - (i % 16);
                    std::printf("offset-symmetry-test: %s first diff 0x%llx\n"
                                "  source:        %s\n"
                                "  decoded image: %s\n"
                                "  rewritten:     %s\n",
                                name.toLocal8Bit().constData(),
                                static_cast<unsigned long long>(i),
                                source.image.mid(base, 32).toHex(' ').constData(),
                                written.image.mid(base, 32).toHex(' ').constData(),
                                rewritten.image.mid(base, 32).toHex(' ').constData());
                }
            }

            if(differences)
                ++failed_seeds;
        }
    }

    reportOffsets(unstable);
    std::printf("offset-symmetry-test: %s (%d of %d model/seed runs unstable)\n",
                failed_seeds == 0 ? "PASS" : "FAIL",
                failed_seeds, seeds * static_cast<int>(sizeof(models) / sizeof(models[0])));
    return failed_seeds == 0 ? 0 : 1;
}
