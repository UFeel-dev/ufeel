#include "FaceRecognition/KnownPeople.hpp"

#include "Utils/ProfileFile.hpp"
#include "Utils/Utf8Path.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <istream>
#include <iterator>
#include <limits>
#include <locale>
#include <numeric>
#include <optional>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

namespace
{

constexpr auto FILE_HEADER = "UFEEL_PEOPLE_V1";
constexpr auto MODEL_ID = "sface_2021dec_int8";
constexpr std::size_t MAXIMUM_PEOPLE = 1000;
constexpr float UNIT_LENGTH_TOLERANCE = 0.01F;

} // namespace

auto normalized(
    const FaceEmbedding& embedding
) -> FaceEmbedding
{
    float const length = std::sqrt(cosineSimilarity(embedding, embedding));
    FaceEmbedding result{};
    if (std::isfinite(length) && length > 0.0F)
    {
        std::ranges::transform(embedding, result.begin(), [length](float value) -> float {
            return value / length;
        });
    }
    return result;
}

auto cosineSimilarity(
    const FaceEmbedding& first, const FaceEmbedding& second
) -> float
{
    return std::inner_product(first.begin(), first.end(), second.begin(), 0.0F);
}

auto KnownPeople::closest(
    const FaceEmbedding& embedding
) const -> std::optional<PersonMatch>
{
    if (people_.empty())
    {
        return std::nullopt;
    }

    PersonMatch best{.id = 0, .similarity = -1.0F};
    float second = -1.0F;
    for (auto const& person : people_)
    {
        float const similarity = cosineSimilarity(person.embedding, embedding);
        if (best.id == 0 || similarity > best.similarity)
        {
            second = best.similarity;
            best.id = person.id;
            best.similarity = similarity;
        }
        else
        {
            second = std::max(second, similarity);
        }
    }
    best.margin = people_.size() > 1 ? best.similarity - second : 1.0F;
    return best;
}

auto KnownPeople::ids() const -> std::vector<std::uint32_t>
{
    std::vector<std::uint32_t> ids;
    ids.reserve(people_.size());
    std::ranges::transform(people_, std::back_inserter(ids), &Person::id);
    return ids;
}

auto KnownPeople::empty() const -> bool
{
    return people_.empty();
}

auto KnownPeople::add(
    const FaceEmbedding& embedding
) -> std::uint32_t
{
    people_.push_back({.id = nextId_, .embedding = normalized(embedding)});
    return nextId_++;
}

void KnownPeople::refine(
    std::uint32_t id, const FaceEmbedding& embedding
)
{
    auto const person = std::ranges::find(people_, id, &Person::id);
    if (person == people_.end())
    {
        return;
    }

    auto const added = normalized(embedding);
    FaceEmbedding sum{};
    std::ranges::transform(person->embedding, added, sum.begin(), std::plus{});
    person->embedding = normalized(sum);
}

auto KnownPeople::forget(
    std::uint32_t id
) -> bool
{
    return std::erase_if(people_, [id](const Person& person) -> bool { return person.id == id; }) >
           0;
}

void KnownPeople::clear()
{
    people_.clear();
}

auto KnownPeople::save(
    const std::string& path
) const -> bool
{
    return writeProfileFile(
        pathFromUtf8(path),
        [this](std::ostream& output) -> void {
            output.imbue(std::locale::classic());
            output.precision(std::numeric_limits<float>::max_digits10);
            output << FILE_HEADER << '\n'
                   << MODEL_ID << '\n'
                   << nextId_ << ' ' << people_.size() << '\n';
            for (auto const& person : people_)
            {
                output << person.id;
                for (float const value : person.embedding)
                {
                    output << ' ' << value;
                }
                output << '\n';
            }
        },
        ProfileAccess::OwnerOnly
    );
}

auto KnownPeople::load(
    const std::string& path
) -> bool
{
    return readProfileFile(pathFromUtf8(path), [this](std::istream& input) -> bool {
        input.imbue(std::locale::classic());
        std::string header;
        std::string model;
        std::uint32_t nextId = 0;
        std::size_t count = 0;
        if (!(input >> header >> model >> nextId >> count) || header != FILE_HEADER ||
            model != MODEL_ID || count > MAXIMUM_PEOPLE)
        {
            return false;
        }

        std::vector<Person> people(count);
        std::uint32_t previousId = 0;
        for (auto& person : people)
        {
            input >> person.id;
            for (float& value : person.embedding)
            {
                input >> value;
            }
            float const length = cosineSimilarity(person.embedding, person.embedding);
            if (!input || person.id <= previousId || person.id >= nextId ||
                !(std::abs(length - 1.0F) <= UNIT_LENGTH_TOLERANCE))
            {
                return false;
            }
            previousId = person.id;
        }

        people_ = std::move(people);
        nextId_ = nextId;
        return true;
    });
}
