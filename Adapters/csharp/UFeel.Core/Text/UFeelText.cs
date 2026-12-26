#nullable enable

using System;
using System.Collections.Generic;
using System.Globalization;
using System.Linq;

namespace UFeel
{
    public static class UFeelText
    {
        public static string Emotions(EmotionResult result)
        {
            if (!result.IsValid)
            {
                return result.Status switch
                {
                    EmotionStatus.FaceUnavailable => "Face not detected",
                    EmotionStatus.NoEmotion => "Face detected, no clear emotion",
                    EmotionStatus.FrameUnavailable => "Camera frame unavailable",
                    EmotionStatus.UnsupportedFeature => "Emotion detection is not built in",
                    EmotionStatus.Calibrating => "Emotion calibration in progress",
                    _ => "Emotion data unavailable",
                };
            }

            if (result.Scores.Count == 0)
                return "No data";

            return string.Join(
                Environment.NewLine,
                result.Scores
                    .OrderByDescending(pair => pair.Value)
                    .Select(pair => string.Format(CultureInfo.InvariantCulture, "{0}: {1:F3}", pair.Key, pair.Value)));
        }

        public static string Affect(EmotionResult result)
        {
            if (result.Affect is not Affect affect)
                return "Valence and arousal unavailable";

            return string.Format(
                CultureInfo.InvariantCulture,
                "Valence: {0:F2}{2}Arousal: {1:F2}",
                affect.Valence,
                affect.Arousal,
                Environment.NewLine);
        }

        public static string DominantEmotion(EmotionResult result)
        {
            return result.Dominant is EmotionType dominant ? dominant.ToString() : "None";
        }

        public static string SpeechToText(SpeechToTextResult result)
        {
            return result.Status switch
            {
                SpeechToTextStatus.Disabled => "Speech recognition is disabled",
                SpeechToTextStatus.NoSpeech => "No speech detected",
                SpeechToTextStatus.Valid => result.Text,
                SpeechToTextStatus.UnsupportedFeature => "Speech recognition is not built in",
                _ => "Speech result unavailable",
            };
        }

        public static string DefaultMicrophone(IReadOnlyList<MicrophoneDevice> microphones)
        {
            if (microphones is null)
                throw new ArgumentNullException(nameof(microphones));

            MicrophoneDevice? device = microphones.FirstOrDefault(microphone => microphone.IsDefault);
            return device is null ? "Default microphone" : $"Default microphone ({device.Name})";
        }

        public static string Directions(EyeTrackingResult result)
        {
            if (!result.IsTracked)
            {
                return result.Status switch
                {
                    EyeTrackingStatus.FaceUnavailable => "Face not detected",
                    EyeTrackingStatus.LowQuality => "Eye landmarks are low quality",
                    EyeTrackingStatus.Disabled => "Eye tracking is disabled",
                    EyeTrackingStatus.FrameUnavailable => "Camera frame unavailable",
                    EyeTrackingStatus.UnsupportedFeature => "Eye tracking is not built in",
                    _ => "Eye tracking unavailable",
                };
            }
            if (result.AreEyesClosed)
                return "Eyes closed";

            List<string> directions = new(2);
            if (result.Directions.HasDirection(EyeTrackingDirection.Left))
                directions.Add("left");
            if (result.Directions.HasDirection(EyeTrackingDirection.Right))
                directions.Add("right");
            if (result.Directions.HasDirection(EyeTrackingDirection.Up))
                directions.Add("up");
            if (result.Directions.HasDirection(EyeTrackingDirection.Down))
                directions.Add("down");
            if (result.Directions.HasDirection(EyeTrackingDirection.Center))
                directions.Add("center");

            return directions.Count == 0 ? "No direction" : string.Join(", ", directions);
        }

        public static string Eyes(EyeTrackingResult result)
        {
            if (!result.IsTracked)
                return string.Empty;

            return string.Format(
                CultureInfo.InvariantCulture,
                "Gaze: ({0:+0.00;-0.00}, {1:+0.00;-0.00}){5}Openness: L {2:F2} R {3:F2}{5}Blinks: {4}",
                result.GazeX,
                result.GazeY,
                result.LeftOpenness,
                result.RightOpenness,
                result.BlinkCount,
                Environment.NewLine);
        }

        public static string EyeTracking(EyeTrackingResult result)
        {
            if (!result.IsValid)
                return "Screen position unavailable";

            return string.Format(
                CultureInfo.InvariantCulture,
                "Recorded: ({0:F3}, {1:F3}){4}Estimated: ({2:F3}, {3:F3}){4}Confidence: {5:P0}",
                result.RecordedX,
                result.RecordedY,
                result.EstimatedX,
                result.EstimatedY,
                Environment.NewLine,
                result.Confidence);
        }

        public static string HeartRate(HeartRateResult result)
        {
            if (result.IsValid)
                return result.Bpm.ToString(CultureInfo.InvariantCulture);

            return result.Status switch
            {
                HeartRateStatus.JsonParseError => "JSON parse error",
                HeartRateStatus.JsonParseOutOfRange => "JSON parse - out of range",
                HeartRateStatus.RequestFailed => "Request failed",
                HeartRateStatus.NoData => "No data",
                HeartRateStatus.WrongPairingCode => "Wrong pairing code",
                HeartRateStatus.UnsupportedFeature => "Heart rate is not built in",
                _ => "Heart rate unavailable",
            };
        }

        public static string HandTracking(HandTrackingResult result)
        {
            if (result is null)
                throw new ArgumentNullException(nameof(result));

            if (!result.IsValid)
            {
                return result.Status switch
                {
                    HandTrackingStatus.HandUnavailable => "No hand",
                    HandTrackingStatus.FrameUnavailable => "Camera frame unavailable",
                    HandTrackingStatus.UnsupportedFeature => "Hand tracking is not built in",
                    _ => "Hand tracking unavailable",
                };
            }

            return string.Join(
                Environment.NewLine,
                result.Hands.Select(hand => string.Format(
                    CultureInfo.InvariantCulture,
                    "{0} hand: {1}{2}, pointer ({3:F2}, {4:F2}){5}",
                    hand.Handedness,
                    hand.Gesture,
                    hand.IsPinching ? ", pinching" : string.Empty,
                    hand.PointerX,
                    hand.PointerY,
                    HandPlacement(hand.Feedback) is { Length: > 0 } advice ? $", {advice}" : string.Empty)));
        }

        /// <summary>Tells the player how to move the hand, empty when it is well placed.</summary>
        public static string HandPlacement(HandFeedback feedback)
        {
            if ((feedback & HandFeedback.TooClose) != 0)
                return "Move back";
            if ((feedback & HandFeedback.TooFar) != 0)
                return "Come closer";
            if ((feedback & HandFeedback.LeftEdge) != 0)
                return "Move right";
            if ((feedback & HandFeedback.RightEdge) != 0)
                return "Move left";
            if ((feedback & HandFeedback.TopEdge) != 0)
                return "Move down";
            if ((feedback & HandFeedback.BottomEdge) != 0)
                return "Raise your hand";

            return string.Empty;
        }

        public static string BodyTracking(BodyTrackingResult result)
        {
            if (result is null)
                throw new ArgumentNullException(nameof(result));

            if (!result.IsValid || result.Body is not { } body)
            {
                return result.Status switch
                {
                    BodyTrackingStatus.BodyUnavailable => "No body",
                    BodyTrackingStatus.FrameUnavailable => "Camera frame unavailable",
                    BodyTrackingStatus.UnsupportedFeature => "Body tracking is not built in",
                    _ => "Body tracking unavailable",
                };
            }

            return string.Format(
                CultureInfo.InvariantCulture,
                "Left arm {0:F0} deg, right arm {1:F0} deg, lean {2:F0} deg{3}",
                body.LeftArm.Angle,
                body.RightArm.Angle,
                body.Lean,
                BodyPlacement(body.Feedback) is { Length: > 0 } advice ? $", {advice}" : string.Empty);
        }

        /// <summary>Tells the player how to move, empty when the body is well placed.</summary>
        public static string BodyPlacement(BodyFeedback feedback)
        {
            if ((feedback & (BodyFeedback.TooClose | BodyFeedback.TopEdge | BodyFeedback.BottomEdge)) != 0)
                return "Step back";
            if ((feedback & BodyFeedback.TooFar) != 0)
                return "Come closer";
            if ((feedback & BodyFeedback.LeftEdge) != 0)
                return "Move right";
            if ((feedback & BodyFeedback.RightEdge) != 0)
                return "Move left";

            return string.Empty;
        }

        public static string FaceRecognition(FaceRecognitionResult result)
        {
            if (result is null)
                throw new ArgumentNullException(nameof(result));

            return result.Status switch
            {
                FaceRecognitionStatus.Valid => string.Format(
                    CultureInfo.InvariantCulture, "Person {0}, similarity {1:F2}", result.PersonId, result.Similarity),
                FaceRecognitionStatus.Remembering => string.Format(
                    CultureInfo.InvariantCulture, "Remembering, {0:F0}%", result.RememberProgress * 100F),
                FaceRecognitionStatus.Checking => "Checking the face",
                FaceRecognitionStatus.Unknown => "Nobody remembered",
                FaceRecognitionStatus.FaceUnavailable => "No face",
                FaceRecognitionStatus.FrameUnavailable => "Camera frame unavailable",
                FaceRecognitionStatus.UnsupportedFeature => "Face recognition is not built in",
                _ => "Face recognition unavailable",
            };
        }

        public static string EyeTrackingCalibrationFailure(EyeTrackingCalibrationDiagnostics diagnostics)
        {
            if (diagnostics is null)
                throw new ArgumentNullException(nameof(diagnostics));

            List<string> lines = new()
            {
                "Failure: " + EyeTrackingCalibrationFailure(diagnostics.FailureReason),
                $"Valid targets: {diagnostics.ValidTargetCount}/{diagnostics.InputTargetCount}",
                $"Targets with enough raw samples: {diagnostics.TargetsWithEnoughRawSamples}",
                $"Targets with enough retained samples: {diagnostics.TargetsWithEnoughRetainedSamples}",
            };

            if (diagnostics.InvalidTargetCount > 0)
                lines.Add($"Invalid targets: {diagnostics.InvalidTargetCount}");

            if (diagnostics.TargetsWithInsufficientRawSamples > 0)
                lines.Add($"Targets with insufficient raw samples: {diagnostics.TargetsWithInsufficientRawSamples}");

            if (diagnostics.TargetsWithInsufficientRetainedSamples > 0)
                lines.Add($"Targets with insufficient retained samples: {diagnostics.TargetsWithInsufficientRetainedSamples}");

            if (diagnostics.MinimumRetainedSamples > 0 || diagnostics.MaximumRetainedSamples > 0)
                lines.Add($"Retained samples per target: {diagnostics.MinimumRetainedSamples}-{diagnostics.MaximumRetainedSamples}");

            lines.Add(string.Format(
                CultureInfo.InvariantCulture,
                "Horizontal span: {0:F3}, vertical span: {1:F3}",
                diagnostics.HorizontalSpan,
                diagnostics.VerticalSpan));

            if (diagnostics.CrossValidationTargetsEvaluated > 0)
            {
                lines.Add($"Cross-validation targets evaluated: {diagnostics.CrossValidationTargetsEvaluated}");
                lines.Add(string.Format(
                    CultureInfo.InvariantCulture,
                    "Mean cross-validation error: {0:F3}",
                    diagnostics.MeanCrossValidationError));
                lines.Add(string.Format(
                    CultureInfo.InvariantCulture,
                    "Maximum cross-validation error: {0:F3}",
                    diagnostics.MaximumCrossValidationError));
            }

            if (diagnostics.RegressionFailures > 0)
                lines.Add($"Regression failures: {diagnostics.RegressionFailures}");

            if (diagnostics.MeanErrorExceeded)
                lines.Add("The mean-error threshold was exceeded.");

            if (diagnostics.MaximumErrorExceeded)
                lines.Add("The maximum-error threshold was exceeded.");

            return string.Join(Environment.NewLine, lines);
        }

        public static string EyeTrackingCalibrationFailure(EyeTrackingCalibrationFailureReason reason)
        {
            return reason switch
            {
                EyeTrackingCalibrationFailureReason.NotCalibrating =>
                    "Eye-tracking calibration was not active. Start a new eye-tracking calibration.",
                EyeTrackingCalibrationFailureReason.TooFewValidTargets =>
                    "Not enough valid calibration targets were collected.",
                EyeTrackingCalibrationFailureReason.InsufficientSamples =>
                    "There were not enough usable samples. Keep your head steady and look directly at each target.",
                EyeTrackingCalibrationFailureReason.InsufficientHorizontalCoverage =>
                    "The calibration targets did not cover enough of the screen horizontally.",
                EyeTrackingCalibrationFailureReason.InsufficientVerticalCoverage =>
                    "The calibration targets did not cover enough of the screen vertically.",
                EyeTrackingCalibrationFailureReason.InsufficientSpatialGridCoverage =>
                    "The targets were not distributed sufficiently across the screen.",
                EyeTrackingCalibrationFailureReason.RegressionFailed =>
                    "The calibration model could not be fitted. Repeat calibration.",
                EyeTrackingCalibrationFailureReason.CrossValidationMeanErrorExceeded =>
                    "Average calibration error was too high. Repeat calibration while looking steadily at each target.",
                EyeTrackingCalibrationFailureReason.CrossValidationMaxErrorExceeded =>
                    "At least one target had excessive prediction error. Repeat calibration and focus on each target.",
                EyeTrackingCalibrationFailureReason.InvalidCrossValidationResult =>
                    "Calibration validation produced an invalid result. Repeat calibration.",
                _ => "Eye-tracking calibration failed without a specific failure reason.",
            };
        }

        public static string EmotionCalibrationFailure(EmotionCalibrationDiagnostics diagnostics)
        {
            if (diagnostics is null)
                throw new ArgumentNullException(nameof(diagnostics));

            List<string> lines = new()
            {
                "Failure: " + EmotionCalibrationFailure(diagnostics.FailureReason),
                $"Emotions with enough samples: {diagnostics.TargetsWithEnoughSamples}/{diagnostics.TargetCount}",
            };

            if (diagnostics.MinimumSamples > 0 || diagnostics.MaximumSamples > 0)
                lines.Add($"Samples per emotion: {diagnostics.MinimumSamples}-{diagnostics.MaximumSamples}");

            if (diagnostics.MeanAccuracy > 0F)
                lines.Add(string.Format(CultureInfo.InvariantCulture, "Mean accuracy: {0:F2}", diagnostics.MeanAccuracy));

            return string.Join(Environment.NewLine, lines);
        }

        public static string EmotionCalibrationFailure(EmotionCalibrationFailureReason reason)
        {
            return reason switch
            {
                EmotionCalibrationFailureReason.NotCalibrating =>
                    "Emotion calibration was not active. Start a new emotion calibration.",
                EmotionCalibrationFailureReason.UnsupportedModel =>
                    "This emotion model cannot be calibrated. Update the UFeel emotion model.",
                EmotionCalibrationFailureReason.MissingEmotions =>
                    "Some emotions were not recorded. Repeat emotion calibration.",
                EmotionCalibrationFailureReason.InsufficientSamples =>
                    "Your face was not visible long enough. Stay in front of the camera and repeat emotion calibration.",
                EmotionCalibrationFailureReason.SolveFailed =>
                    "The emotion calibration could not be fitted. Repeat emotion calibration.",
                EmotionCalibrationFailureReason.IndistinctExpressions =>
                    "The expressions were too similar to tell apart. Repeat emotion calibration with clearer expressions.",
                _ => "Emotion calibration failed without a specific failure reason.",
            };
        }

        public static string EmotionCalibrationTip(EmotionType emotion)
        {
            return emotion switch
            {
                EmotionType.Angry => "Look angry: lower and pull your eyebrows together, glare and press your lips",
                EmotionType.Disgusted => "Look disgusted: wrinkle your nose and raise your upper lip",
                EmotionType.Fearful =>
                    "Look fearful: raise and pull your eyebrows together, open your eyes wide and stretch your lips",
                EmotionType.Happy => "Look happy: smile",
                EmotionType.Neutral => "Look neutral: relax your face",
                EmotionType.Sad =>
                    "Look sad: lower the corners of your mouth and raise the inner ends of your eyebrows",
                EmotionType.Surprised => "Look surprised: raise your eyebrows, open your eyes and your mouth",
                _ => "Act the emotion",
            };
        }

        public static string EmotionCalibrationHint(EmotionType emotion)
        {
            return $"{emotion} was hard to tell apart: recalibrate with a clearer expression";
        }
    }
}
