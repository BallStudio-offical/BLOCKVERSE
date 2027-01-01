#pragma once

#include <iosfwd>
#include <string>
#include <string_view>

namespace blockverse {

class Component {
public:
    virtual ~Component() = default;

    // This identifier is part of the serialized project format and must stay stable.
    [[nodiscard]] virtual std::string_view typeId() const noexcept = 0;

    // Components own the format of their payload. Payloads are stored as quoted text.
    [[nodiscard]] virtual bool serialize(std::ostream& output,
                                         std::string* error = nullptr) const = 0;
    [[nodiscard]] virtual bool deserialize(std::istream& input,
                                           std::string* error = nullptr) = 0;
};

} // namespace blockverse
