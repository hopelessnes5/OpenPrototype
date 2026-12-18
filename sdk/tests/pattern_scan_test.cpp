#include "../include/openprototype/pattern_scan.hpp"

#include <cassert>
#include <cstring>
#include <vector>

using namespace openprototype::sdk;

namespace {

std::vector<Signature> sig(const char* text) {
    Signature signature;
    assert(parse_signature(text, signature));
    return {signature};
}

void test_unique_match() {
    // Synthetic image: the main_view prologue fragment appears once.
    std::vector<std::uint8_t> image(64, 0);
    const std::uint8_t fragment[] = {0x83, 0xEC, 0x6C, 0x53, 0x8B, 0x5C, 0x24, 0x74};
    std::memcpy(image.data() + 24, fragment, sizeof(fragment));
    assert(find_unique(image.data(), image.size(), sig("83 EC 6C 53 8B ?? ?? 74")) == 24);
    assert(find_unique(image.data(), image.size(), sig("DE AD BE EF")) == -1);
}

void test_ambiguous_match() {
    std::vector<std::uint8_t> image(64, 0);
    image[10] = 0x83; image[11] = 0xEC;
    image[40] = 0x83; image[41] = 0xEC;
    assert(find_unique(image.data(), image.size(), sig("83 EC")) == -2);
}

void test_variant_agreement() {
    // Two builds' variants are acceptable only when they agree on one offset.
    std::vector<std::uint8_t> image(64, 0);
    image[8] = 0x51; image[9] = 0x53;
    image[10] = 0x56; image[11] = 0x57;
    Signature a, b;
    assert(parse_signature("51 53 56", a));
    assert(parse_signature("51 ?? 56", b));
    assert(find_unique(image.data(), image.size(), {a, b}) == 8);
}

void test_call_target() {
    // E8 <rel32> at offset 16 targeting offset 32: rel32 = 32 - (16 + 5) = 11.
    std::vector<std::uint8_t> image(64, 0);
    image[16] = 0xE8;
    const std::int32_t displacement = 11;
    std::memcpy(image.data() + 17, &displacement, sizeof(displacement));
    assert(call_target_matches(image.data(), 16, 32));
    assert(!call_target_matches(image.data(), 16, 33));
}

void test_malformed() {
    Signature signature;
    assert(!parse_signature("8", signature));
    assert(!parse_signature("GG GG", signature));
    assert(!parse_signature("", signature));
}

} // namespace

int main() {
    test_unique_match();
    test_ambiguous_match();
    test_variant_agreement();
    test_call_target();
    test_malformed();
    return 0;
}
