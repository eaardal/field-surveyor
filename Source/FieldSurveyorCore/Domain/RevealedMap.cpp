#include "Domain/RevealedMap.h"

#include <algorithm>
#include <cmath>

namespace FieldSurveyor::Domain
{
    namespace
    {
        // The game's fog of war marks uncovered ground at about half brightness.
        constexpr int RevealScale = 2;

        // The side of a square image of this many pixels; 0 for none.
        int SquareSide(std::size_t pixels)
        {
            const auto side = static_cast<std::size_t>(std::lround(std::sqrt(static_cast<double>(pixels))));
            return pixels > 0 && side * side == pixels ? static_cast<int>(side) : 0;
        }
    }

    std::uint8_t RevealedMap::At(double across, double down) const
    {
        if (Resolution <= 0)
        {
            return 0;
        }
        auto cell = [this](double at)
        {
            return std::clamp(static_cast<int>(std::floor(at * Resolution)), 0, Resolution - 1);
        };
        return Revealed[static_cast<std::size_t>(cell(down) * Resolution + cell(across))];
    }

    std::optional<RevealedMap> RevealedMapFromFogOfWar(std::span<const std::uint8_t> raw)
    {
        int bytesPerPixel = 4;
        int side = raw.size() % 4 == 0 ? SquareSide(raw.size() / 4) : 0;
        if (side == 0)
        {
            bytesPerPixel = 1;
            side = SquareSide(raw.size());
        }
        if (side == 0)
        {
            return std::nullopt;
        }
        const auto pixels = static_cast<std::size_t>(side) * static_cast<std::size_t>(side);
        const auto stride = static_cast<std::size_t>(bytesPerPixel);

        // Which channels vary over the image, and whether every channel is set.
        std::vector<bool> varies(stride, false);
        bool everySet = true;
        for (std::size_t channel = 0; channel < stride; ++channel)
        {
            const std::uint8_t first = raw[channel];
            everySet = everySet && first > 0;
            for (std::size_t pixel = 1; pixel < pixels && !varies[channel]; ++pixel)
            {
                varies[channel] = raw[pixel * stride + channel] != first;
            }
        }

        RevealedMap map{.Resolution = side, .Revealed = std::vector<std::uint8_t>(pixels, 0)};
        if (std::ranges::none_of(varies, [](bool each) { return each; }))
        {
            std::ranges::fill(map.Revealed, everySet ? std::uint8_t{255} : std::uint8_t{0});
            return map;
        }
        for (std::size_t pixel = 0; pixel < pixels; ++pixel)
        {
            std::uint8_t brightest = 0;
            for (std::size_t channel = 0; channel < stride; ++channel)
            {
                if (varies[channel])
                {
                    brightest = std::max(brightest, raw[pixel * stride + channel]);
                }
            }
            map.Revealed[pixel] = static_cast<std::uint8_t>(std::min(brightest * RevealScale, 255));
        }
        return map;
    }
}
