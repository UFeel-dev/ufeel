#include "TestHarness/Harness.hpp"
#include "TestHarness/Ui.hpp"
#include "ufeel/Model/Detection.hpp"
#include "ufeel/Model/FaceRecognitionResult.hpp"
#include "ufeel/Native/Processor.hpp"
#include "ufeel/Text/Text.hpp"

#include <array>
#include <optional>
#include <raylib.h>

auto Harness::drawFaceRecognitionTab(
    Vector2 position, float width, bool interactive
) -> float
{
    const ufeel::FaceRecognitionResult& result = snapshot_->faceRecognition;
    const bool remembering = result.status == ufeel::FaceRecognitionStatus::Remembering;
    const bool ready = interactive && !pendingPeople_.valid();
    const std::array<ui::Item, 4> items{
        ui::Heading{
            .text = "Face recognition",
            .action =
                ui::Action{
                    .label = recognizing_ ? "Stop" : "Start",
                    .enabled = interactive,
                    .onClick = [this]() -> void { toggleFaceRecognition(); },
                },
        },
        ui::Paragraph{.text = recognizing_ ? ufeel::text::faceRecognition(result) : "Off"},
        ui::Buttons{
            .actions =
                {
                    ui::Action{
                        .label = remembering ? "Cancel" : "Remember this face",
                        .enabled = ready && recognizing_,
                        .onClick = [this, remembering]() -> void {
                            pendingPeople_ = session_->execute(
                                [remembering](ufeel::Processor& processor) -> void {
                                    remembering ? processor.cancelRememberingFace()
                                                : processor.beginRememberingFace();
                                }
                            );
                        },
                    },
                    ui::Action{
                        .label = "Forget everyone",
                        .enabled = ready,
                        .onClick = [this]() -> void {
                            pendingPeople_ =
                                session_->execute([](ufeel::Processor& processor) -> void {
                                    processor.forgetEveryone();
                                });
                        },
                    },
                },
        },
        ui::Paragraph{
            .text = "Faces are kept until the harness closes, never saved.",
            .color = ui::color::mutedText,
        },
    };
    return ui::panel(position, width, items);
}

void Harness::toggleFaceRecognition()
{
    recognizing_ = !recognizing_;
    recognizing_ ? session_->demand().pin(ufeel::DetectionType::FaceRecognition)
                 : session_->demand().unpin(ufeel::DetectionType::FaceRecognition);
}
