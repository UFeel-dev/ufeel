#ifndef FACERECOGNITION_KNOWNPEOPLE_HPP
#define FACERECOGNITION_KNOWNPEOPLE_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

constexpr std::size_t FACE_EMBEDDING_SIZE = 128;

using FaceEmbedding = std::array<float, FACE_EMBEDDING_SIZE>;

/** Zero-filled when the embedding has no direction. */
[[nodiscard]] auto normalized(const FaceEmbedding& embedding) -> FaceEmbedding;
[[nodiscard]] auto cosineSimilarity(const FaceEmbedding& first, const FaceEmbedding& second)
    -> float;

struct PersonMatch
{
    std::uint32_t id = 0;
    float similarity = 0.0F;
    /** Lead over the second closest person, 1 when nobody else is known. */
    float margin = 1.0F;
};

class KnownPeople
{
public:

    [[nodiscard]] auto closest(const FaceEmbedding& embedding) const -> std::optional<PersonMatch>;
    [[nodiscard]] auto ids() const -> std::vector<std::uint32_t>;
    [[nodiscard]] auto empty() const -> bool;

    auto add(const FaceEmbedding& embedding) -> std::uint32_t;
    void refine(std::uint32_t id, const FaceEmbedding& embedding);
    auto forget(std::uint32_t id) -> bool;
    void clear();

    [[nodiscard]] auto save(const std::string& path) const -> bool;
    [[nodiscard]] auto load(const std::string& path) -> bool;

private:

    struct Person
    {
        std::uint32_t id = 0;
        FaceEmbedding embedding{};
    };

    std::vector<Person> people_;
    std::uint32_t nextId_ = 1;
};

#endif // FACERECOGNITION_KNOWNPEOPLE_HPP
