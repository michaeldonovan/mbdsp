#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <type_traits>

#include <etl/crc16.h>
#include <etl/optional.h>
#include <rfl/to_view.hpp>

namespace mbdaisy
{
template <class Data>
struct FlashData
{
    std::uint32_t body_size;
    std::uint16_t version;
    etl::crc16::value_type crc;
    std::array<std::uint8_t, sizeof(Data)> body;

    // Number of bytes to write to flash: the header and the used part of the body
    std::size_t size() const { return offsetof(FlashData, body) + body_size; }
};

// Sum of the field sizes of Data, which is the body size that Serialize writes
template <typename Data>
std::size_t BodySize()
{
    std::size_t size = 0;
    Data data{};
    rfl::to_view(data).apply([&](const auto& f) { size += sizeof(*f.value()); });
    return size;
}

template <typename Data>
FlashData<Data> Serialize(std::uint16_t version, const Data& input)
{
    static_assert(std::is_trivially_copyable_v<Data>);
    FlashData<Data> flashData{};
    flashData.version = version;

    auto body_end = flashData.body.begin();
    rfl::to_view(input).apply([&](const auto& f) {
        const auto f_size = sizeof(*f.value());
        std::memcpy(&*body_end, f.value(), f_size);
        std::advance(body_end, f_size);
    });

    flashData.crc = etl::crc16(flashData.body.begin(), body_end).value();
    flashData.body_size = std::distance(flashData.body.begin(), body_end);
    return flashData;
}

// flashData comes from flash, so every header field is checked before use.
template <typename Data>
etl::optional<Data> Deserialize(std::uint16_t expectedVersion, const FlashData<Data>& flashData)
{
    static_assert(std::is_trivially_copyable_v<Data>);
    if(expectedVersion != flashData.version) { return {}; }

    // Also rejects data written for a Data with a different layout
    if(flashData.body_size != BodySize<Data>()) { return {}; }

    const auto body_end = std::next(flashData.body.begin(), flashData.body_size);
    if(etl::crc16(flashData.body.begin(), body_end).value() != flashData.crc) { return {}; }

    etl::optional<Data> output = Data{};
    auto iter = flashData.body.begin();
    rfl::to_view(*output).apply([&](const auto& f) {
        const auto f_size = sizeof(*f.value());
        std::memcpy(f.value(), &*iter, f_size);
        std::advance(iter, f_size);
    });
    return output;
}
}  // namespace mbdaisy
