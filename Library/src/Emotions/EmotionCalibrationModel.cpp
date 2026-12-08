#include "Emotions/EmotionCalibrationModel.hpp"

#include "Utils/ProfileFile.hpp"
#include "Utils/Utf8Path.hpp"
#include "opencv2/core.hpp"
#include "opencv2/core/base.hpp"
#include "opencv2/core/hal/interface.h"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <istream>
#include <iterator>
#include <limits>
#include <numeric>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{

constexpr double RIDGE_PENALTY = 1.0;
constexpr double ACTIVATION_THRESHOLD = 0.4;
constexpr double MINIMUM_MEAN_ACCURACY = 0.5;
constexpr double MINIMUM_TEMPERATURE = 0.005;
constexpr double MAXIMUM_TEMPERATURE = 1.0;
constexpr int TEMPERATURE_SEARCH_STEPS = 60;
constexpr double PROBABILITY_FLOOR = 1e-12;
constexpr std::string_view PROFILE_SIGNATURE = "UFEEL_EMOTION_PROFILE";
constexpr std::uint32_t PROFILE_VERSION = 1;

struct Samples
{
    cv::Mat features;
    std::vector<int> labels;
    std::vector<bool> secondHalf;
};

struct Scores
{
    cv::Mat values;
    std::vector<int> labels;
};

auto unit(
    const std::vector<float>& values
) -> std::optional<cv::Mat>
{
    cv::Mat row;
    cv::Mat(values).reshape(1, 1).convertTo(row, CV_64F);
    const double norm = cv::norm(row);
    if (!cv::checkRange(row) || norm <= 0.0)
    {
        return std::nullopt;
    }
    return cv::Mat(row / norm);
}

auto softmax(
    const cv::Mat& scores
) -> cv::Mat
{
    double highest = 0.0;
    cv::minMaxLoc(scores, nullptr, &highest);
    cv::Mat exponentials;
    cv::exp(scores - highest, exponentials);
    return exponentials / cv::sum(exponentials).val[0];
}

auto findTarget(
    const std::vector<EmotionCalibrationTarget>& targets, const std::string& emotion
) -> std::vector<EmotionCalibrationTarget>::const_iterator
{
    return std::ranges::find(targets, emotion, &EmotionCalibrationTarget::emotion);
}

auto usableRows(
    const EmotionCalibrationTarget& target, std::size_t featureSize
) -> std::vector<cv::Mat>
{
    std::vector<cv::Mat> rows;
    for (const auto& sample : target.samples)
    {
        if (rows.size() == EMOTION_CALIBRATION_MAXIMUM_SAMPLES_PER_TARGET)
        {
            break;
        }
        if (sample.size() != featureSize)
        {
            continue;
        }
        if (auto row = unit(sample))
        {
            rows.push_back(std::move(*row));
        }
    }
    return rows;
}

auto ridge(
    const cv::Mat& features, const std::vector<int>& labels, int classCount
) -> std::optional<cv::Mat>
{
    cv::Mat targets(features.rows, classCount, CV_64F, cv::Scalar(-1.0 / classCount));
    int row = 0;
    for (const int label : labels)
    {
        targets.at<double>(row++, label) += 1.0;
    }

    const cv::Mat gram = features * features.t() +
                         RIDGE_PENALTY * cv::Mat::eye(features.rows, features.rows, CV_64F);
    cv::Mat dual;
    if (!cv::solve(gram, targets, dual, cv::DECOMP_CHOLESKY))
    {
        return std::nullopt;
    }
    return cv::Mat(features.t() * dual);
}

auto selectHalf(
    const Samples& samples, bool secondHalf
) -> Samples
{
    Samples selected;
    for (int row = 0; row < samples.features.rows; ++row)
    {
        const auto index = static_cast<std::size_t>(row);
        if (samples.secondHalf.at(index) == secondHalf)
        {
            selected.features.push_back(samples.features.row(row));
            selected.labels.push_back(samples.labels.at(index));
        }
    }
    return selected;
}

auto outOfFoldScores(
    const Samples& samples, int classCount
) -> std::optional<Scores>
{
    Scores scores;
    for (const bool secondHalf : {false, true})
    {
        const auto training = selectHalf(samples, !secondHalf);
        const auto heldOut = selectHalf(samples, secondHalf);
        const auto weights = ridge(training.features, training.labels, classCount);
        if (!weights)
        {
            return std::nullopt;
        }
        scores.values.push_back(cv::Mat(heldOut.features * *weights));
        scores.labels.insert(scores.labels.end(), heldOut.labels.begin(), heldOut.labels.end());
    }
    return scores;
}

auto accuracyPerClass(
    const Scores& scores, std::size_t classCount
) -> std::vector<double>
{
    std::vector<double> correct(classCount, 0.0);
    std::vector<double> seen(classCount, 0.0);
    int row = 0;
    for (const int label : scores.labels)
    {
        cv::Point best;
        cv::minMaxLoc(scores.values.row(row++), nullptr, nullptr, nullptr, &best);
        const auto index = static_cast<std::size_t>(label);
        seen.at(index) += 1.0;
        if (best.x == label)
        {
            correct.at(index) += 1.0;
        }
    }
    std::ranges::transform(correct, seen, correct.begin(), std::divides<>());
    return correct;
}

auto meanNegativeLogLikelihood(
    const Scores& scores, double temperature
) -> double
{
    double total = 0.0;
    int row = 0;
    for (const int label : scores.labels)
    {
        const cv::Mat probabilities = softmax(scores.values.row(row++) / temperature);
        total -= std::log(std::max(probabilities.at<double>(0, label), PROBABILITY_FLOOR));
    }
    return total / scores.values.rows;
}

auto fitTemperature(
    const Scores& scores
) -> double
{
    const double ratio = (std::sqrt(5.0) - 1.0) / 2.0;
    double low = std::log(MINIMUM_TEMPERATURE);
    double high = std::log(MAXIMUM_TEMPERATURE);
    double left = high - (ratio * (high - low));
    double right = low + (ratio * (high - low));
    double leftValue = meanNegativeLogLikelihood(scores, std::exp(left));
    double rightValue = meanNegativeLogLikelihood(scores, std::exp(right));

    for (int step = 0; step < TEMPERATURE_SEARCH_STEPS; ++step)
    {
        if (leftValue < rightValue)
        {
            high = right;
            right = left;
            rightValue = leftValue;
            left = high - (ratio * (high - low));
            leftValue = meanNegativeLogLikelihood(scores, std::exp(left));
        }
        else
        {
            low = left;
            left = right;
            leftValue = rightValue;
            right = low + (ratio * (high - low));
            rightValue = meanNegativeLogLikelihood(scores, std::exp(right));
        }
    }
    return std::exp((low + high) / 2.0);
}

auto fail(
    EmotionCalibrationDiagnostics& diagnostics, EmotionCalibrationFailureReason reason
) -> std::optional<EmotionCalibrationModel>
{
    diagnostics.failureReason = reason;
    return std::nullopt;
}

} // namespace

auto emotionCalibrationFailureReasonToString(
    EmotionCalibrationFailureReason reason
) -> const char*
{
    switch (reason)
    {
    case EmotionCalibrationFailureReason::None:
        return "No failure";
    case EmotionCalibrationFailureReason::NotCalibrating:
        return "Emotion calibration was not active";
    case EmotionCalibrationFailureReason::UnsupportedModel:
        return "The emotion model does not export its features";
    case EmotionCalibrationFailureReason::MissingEmotions:
        return "One or more emotions were not recorded";
    case EmotionCalibrationFailureReason::InsufficientSamples:
        return "Insufficient face samples for one or more emotions";
    case EmotionCalibrationFailureReason::SolveFailed:
        return "Fitting the emotion calibration failed";
    case EmotionCalibrationFailureReason::IndistinctExpressions:
        return "The recorded expressions are too similar to tell apart";
    }

    return "Unknown emotion calibration failure";
}

auto EmotionCalibrationModel::fit(
    const std::vector<std::string>& classes,
    const std::vector<EmotionCalibrationTarget>& targets,
    std::size_t featureSize,
    const std::string& modelId,
    EmotionCalibrationDiagnostics* diagnostics
) -> std::optional<EmotionCalibrationModel>
{
    EmotionCalibrationDiagnostics local;
    auto& report = diagnostics != nullptr ? *diagnostics : local;
    report = {};
    report.targetCount = classes.size();

    if (classes.empty() || featureSize == 0 || modelId.empty())
    {
        return fail(report, EmotionCalibrationFailureReason::UnsupportedModel);
    }

    Samples samples;
    std::vector<std::size_t> counts;
    bool missing = false;
    for (const auto& emotion : classes)
    {
        const auto target = findTarget(targets, emotion);
        missing = missing || target == targets.end();
        const auto rows =
            target == targets.end() ? std::vector<cv::Mat>() : usableRows(*target, featureSize);

        const auto label = static_cast<int>(counts.size());
        for (std::size_t index = 0; index < rows.size(); ++index)
        {
            samples.features.push_back(rows.at(index));
            samples.labels.push_back(label);
            samples.secondHalf.push_back(index >= rows.size() / 2);
        }
        counts.push_back(rows.size());
    }

    report.minimumSamples = std::ranges::min(counts);
    report.maximumSamples = std::ranges::max(counts);
    report.targetsWithEnoughSamples =
        static_cast<std::size_t>(std::ranges::count_if(counts, [](std::size_t count) -> bool {
            return count >= EMOTION_CALIBRATION_MINIMUM_SAMPLES_PER_TARGET;
        }));
    if (missing)
    {
        return fail(report, EmotionCalibrationFailureReason::MissingEmotions);
    }
    if (report.targetsWithEnoughSamples < classes.size())
    {
        return fail(report, EmotionCalibrationFailureReason::InsufficientSamples);
    }

    const auto classCount = static_cast<int>(classes.size());
    const auto scores = outOfFoldScores(samples, classCount);
    if (!scores)
    {
        return fail(report, EmotionCalibrationFailureReason::SolveFailed);
    }

    const auto accuracies = accuracyPerClass(*scores, classes.size());
    const auto weakest = std::ranges::min_element(accuracies);
    const auto& weakestEmotion =
        classes.at(static_cast<std::size_t>(std::distance(accuracies.begin(), weakest)));
    report.meanAccuracy = std::accumulate(accuracies.begin(), accuracies.end(), 0.0) /
                          static_cast<double>(accuracies.size());
    report.weakestTarget = static_cast<std::size_t>(
        std::distance(targets.begin(), findTarget(targets, weakestEmotion))
    );
    report.weakestTargetAccuracy = *weakest;
    if (report.meanAccuracy < MINIMUM_MEAN_ACCURACY)
    {
        return fail(report, EmotionCalibrationFailureReason::IndistinctExpressions);
    }

    auto weights = ridge(samples.features, samples.labels, classCount);
    if (!weights)
    {
        return fail(report, EmotionCalibrationFailureReason::SolveFailed);
    }

    EmotionCalibrationModel model;
    model.classes_ = classes;
    model.modelId_ = modelId;
    model.weights_ = std::move(*weights);
    model.temperature_ = fitTemperature(*scores);
    model.activationThreshold_ = ACTIVATION_THRESHOLD;
    return model;
}

auto EmotionCalibrationModel::probabilities(
    const std::vector<float>& features
) const -> std::vector<float>
{
    const auto row =
        isValid() && std::cmp_equal(features.size(), weights_.rows) ? unit(features) : std::nullopt;
    if (!row)
    {
        return std::vector<float>(classes_.size(), 1.0F / static_cast<float>(classes_.size()));
    }

    const cv::Mat probabilities = softmax((*row * weights_) / temperature_);
    return {probabilities.begin<double>(), probabilities.end<double>()};
}

auto EmotionCalibrationModel::activationThreshold() const -> float
{
    return static_cast<float>(activationThreshold_);
}

auto EmotionCalibrationModel::isValid() const -> bool
{
    return !weights_.empty() && temperature_ > 0.0;
}

auto EmotionCalibrationModel::save(
    const std::string& path
) const -> bool
{
    if (!isValid() || path.empty() || !cv::checkRange(weights_))
    {
        return false;
    }

    return writeProfileFile(pathFromUtf8(path), [this](std::ostream& output) -> void {
        output.precision(std::numeric_limits<double>::max_digits10);
        output << PROFILE_SIGNATURE << ' ' << PROFILE_VERSION << ' ' << weights_.rows << ' '
               << weights_.cols << '\n'
               << modelId_ << '\n';
        for (const auto& name : classes_)
        {
            output << name << ' ';
        }
        output << '\n' << temperature_ << ' ' << activationThreshold_ << '\n';
        for (int row = 0; row < weights_.rows; ++row)
        {
            for (int column = 0; column < weights_.cols; ++column)
            {
                output << weights_.at<double>(row, column) << ' ';
            }
            output << '\n';
        }
    });
}

auto EmotionCalibrationModel::load(
    const std::string& path,
    const std::vector<std::string>& classes,
    std::size_t featureSize,
    const std::string& modelId
) -> bool
{
    if (path.empty() || classes.empty() || featureSize == 0 || modelId.empty())
    {
        return false;
    }

    return readProfileFile(pathFromUtf8(path), [&](std::istream& input) -> bool {
        std::string signature;
        std::uint32_t version = 0;
        std::size_t rowCount = 0;
        std::size_t columnCount = 0;
        std::string storedModelId;
        if (!(input >> signature >> version >> rowCount >> columnCount >> storedModelId) ||
            signature != PROFILE_SIGNATURE || version != PROFILE_VERSION ||
            rowCount != featureSize || columnCount != classes.size() || storedModelId != modelId)
        {
            return false;
        }

        for (const auto& expected : classes)
        {
            std::string name;
            if (!(input >> name) || name != expected)
            {
                return false;
            }
        }

        EmotionCalibrationModel loaded;
        if (!(input >> loaded.temperature_ >> loaded.activationThreshold_))
        {
            return false;
        }
        const bool parametersValid =
            std::isfinite(loaded.temperature_) && loaded.temperature_ > 0.0 &&
            loaded.activationThreshold_ > 0.0 && loaded.activationThreshold_ < 1.0;
        if (!parametersValid)
        {
            return false;
        }

        loaded.weights_ =
            cv::Mat(static_cast<int>(rowCount), static_cast<int>(columnCount), CV_64F);
        for (int row = 0; row < loaded.weights_.rows; ++row)
        {
            for (int column = 0; column < loaded.weights_.cols; ++column)
            {
                double value = 0.0;
                if (!(input >> value) || !std::isfinite(value))
                {
                    return false;
                }
                loaded.weights_.at<double>(row, column) = value;
            }
        }

        std::string extraData;
        if (input >> extraData)
        {
            return false;
        }

        loaded.classes_ = classes;
        loaded.modelId_ = modelId;
        *this = loaded;
        return true;
    });
}
