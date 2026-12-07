#pragma once

#include <compare>
#include <cstddef>
#include <functional>
#include <string>
#include <utility>

namespace FieldSurveyor::Domain
{
    // A string identifier that is its own type per Tag, so a NodeId can never be passed where a
    // ResourceId is expected. Ids wrap the game's path names and Field Architect's UUID strings,
    // never pointers, so saved pins survive patches.
    template <typename Tag>
    class StringId
    {
    public:
        StringId() = default;

        explicit StringId(std::string value) : Text(std::move(value)) {}

        const std::string& Value() const { return Text; }

        bool IsEmpty() const { return Text.empty(); }

        friend bool operator==(const StringId&, const StringId&) = default;
        friend std::strong_ordering operator<=>(const StringId&, const StringId&) = default;

    private:
        std::string Text;
    };
}

template <typename Tag>
struct std::hash<FieldSurveyor::Domain::StringId<Tag>>
{
    std::size_t operator()(const FieldSurveyor::Domain::StringId<Tag>& id) const noexcept
    {
        return std::hash<std::string>{}(id.Value());
    }
};
