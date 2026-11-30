#ifndef ADAPTERS_CPP_TESTSUPPORT_FAKEPROCESSOR_HPP
#define ADAPTERS_CPP_TESTSUPPORT_FAKEPROCESSOR_HPP

#include "Wrapper/support/ProcessorBackendFake.hpp"
#include "internal/UFeelProcessor.hpp"
#include "ufeel/Model/FrameSource.hpp"
#include "ufeel/Native/Processor.hpp"

#include <cstdint>
#include <memory>
#include <utility>

struct FakeProcessor
{
    ProcessorBackendFake* backend;
    ufeel::Processor processor;
};

inline auto makeFakeProcessor(
    ufeel::FrameSourceKind frameSource = ufeel::FrameSourceKind::Camera,
    std::uint32_t unsupportedFeatures = None
) -> FakeProcessor
{
    auto backend = std::make_unique<ProcessorBackendFake>();
    auto* fake = backend.get();
    fake->unsupportedFeatures = unsupportedFeatures;
    return {
        .backend = fake,
        .processor = ufeel::Processor::adopt(new UFeelProcessor(std::move(backend)), frameSource),
    };
}

#endif // ADAPTERS_CPP_TESTSUPPORT_FAKEPROCESSOR_HPP
