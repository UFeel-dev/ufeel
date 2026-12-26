#nullable enable
#pragma warning disable SA1649

using System;
using System.Runtime.InteropServices;

namespace UFeel.Interop
{
    // ! must match the structs of ufeel.h exactly

    [StructLayout(LayoutKind.Sequential)]
    internal struct NativeFrame
    {
        public IntPtr Data;
        public int Width;
        public int Height;
        public int Channels;
        public int Stride;
        public ulong DataSize;
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct NativeEmotion
    {
        public IntPtr Name;
        public float Value;
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct NativeFrameSource
    {
        public int Kind;
        public int CameraIndex;
        public IntPtr VideoPath;
        public int Loop;
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct NativeCamera
    {
        public IntPtr Id;
        public IntPtr Name;
        public int IsInfrared;
        public int IsDefault;
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct NativeCamerasResult
    {
        public int Count;
        public IntPtr Cameras;
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct NativeRect
    {
        public float X;
        public float Y;
        public float Width;
        public float Height;
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct NativeAffect
    {
        public int Source;
        public float Valence;
        public float Arousal;
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct NativeEmotionsResult
    {
        public int Status;
        public int Count;
        public IntPtr Emotions;
        public int ScoreCount;
        public IntPtr Scores;
        public int HasFace;
        public NativeRect Face;
        public NativeAffect Affect;
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct NativeEyeTrackingResult
    {
        public int Status;
        public float X;
        public float Y;
        public float RecordedX;
        public float RecordedY;
        public float Confidence;
        public int Directions;
        public float GazeX;
        public float GazeY;
        public float LeftOpenness;
        public float RightOpenness;
        public int EyeState;
        public uint BlinkCount;
        public float EyesClosedSeconds;
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct NativeEyeTrackingCalibrationProgress
    {
        public int TargetsWithEnoughSamples;
        public int TargetCount;
        public int SamplesForCurrentTarget;
        public int RequiredSamplesPerTarget;
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct NativeEyeTrackingCalibrationDiagnostics
    {
        public int FailureReason;
        public int InputTargetCount;
        public int TargetsWithEnoughRawSamples;
        public int TargetsWithEnoughRetainedSamples;
        public int ValidTargetCount;
        public int MinimumRetainedSamples;
        public int MaximumRetainedSamples;
        public float HorizontalSpan;
        public float VerticalSpan;
        public float MeanCrossValidationError;
        public float MaximumCrossValidationError;
        public int CrossValidationTargetsEvaluated;
        public int MeanErrorExceeded;
        public int MaximumErrorExceeded;
        public int RegressionFailures;
        public int InvalidTargetCount;
        public int TargetsWithInsufficientRawSamples;
        public int TargetsWithInsufficientRetainedSamples;
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct NativeEmotionCalibrationProgress
    {
        public int TargetsWithEnoughSamples;
        public int TargetCount;
        public int SamplesForCurrentTarget;
        public int RequiredSamplesPerTarget;
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct NativeEmotionCalibrationDiagnostics
    {
        public int FailureReason;
        public int TargetCount;
        public int TargetsWithEnoughSamples;
        public int MinimumSamples;
        public int MaximumSamples;
        public float MeanAccuracy;
        public int WeakestTarget;
        public float WeakestTargetAccuracy;
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct NativeSpeechToTextResult
    {
        public int Status;
        public IntPtr Speech;
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct NativeMicrophone
    {
        public IntPtr Id;
        public IntPtr Name;
        public int IsDefault;
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct NativeMicrophonesResult
    {
        public int Count;
        public IntPtr Microphones;
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct NativeSpeechWord
    {
        public IntPtr Word;
        public float Confidence;
        public float Start;
        public float End;
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct NativeSpeechUtterance
    {
        public long UtteranceId;
        public int IsFinal;
        public int WordCount;
        public IntPtr Text;
        public IntPtr Words;
        public float PeakLevel;
        public float MeanLevel;
        public long TimestampMilliseconds;
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct NativeSpeechEndpointer
    {
        public int Mode;
        public float StartMaxSeconds;
        public float EndSilenceSeconds;
        public float MaxSeconds;
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct NativePoint3
    {
        public float X;
        public float Y;
        public float Z;
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct NativeHand
    {
        public const int LandmarkCount = 21;
        public const int FingerCount = 5;

        public int Id;
        public int Handedness;
        public float HandednessScore;
        public float Presence;
        public NativeRect Box;

        [MarshalAs(UnmanagedType.ByValArray, SizeConst = LandmarkCount)]
        public NativePoint3[] Landmarks;

        [MarshalAs(UnmanagedType.ByValArray, SizeConst = LandmarkCount)]
        public NativePoint3[] WorldLandmarks;

        public float PointerX;
        public float PointerY;
        public float VelocityX;
        public float VelocityY;
        public int Gesture;
        public float GestureScore;
        public int ExtendedFingers;

        [MarshalAs(UnmanagedType.ByValArray, SizeConst = FingerCount)]
        public float[] FingerCurl;

        public float PinchStrength;
        public int IsPinching;
        public uint PinchCount;
        public int LastSwipe;
        public uint SwipeCount;
        public int Feedback;
        public float TrackedSeconds;

        public static NativeHand Empty()
        {
            return new NativeHand
            {
                Landmarks = new NativePoint3[LandmarkCount],
                WorldLandmarks = new NativePoint3[LandmarkCount],
                FingerCurl = new float[FingerCount],
            };
        }
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct NativeHandTrackingResult
    {
        public const int MaxHands = 2;

        public int Status;
        public int Count;

        [MarshalAs(UnmanagedType.ByValArray, SizeConst = MaxHands)]
        public NativeHand[] Hands;

        public static NativeHandTrackingResult Empty()
        {
            NativeHand[] hands = new NativeHand[MaxHands];
            for (int i = 0; i < hands.Length; i++)
                hands[i] = NativeHand.Empty();

            return new NativeHandTrackingResult { Hands = hands };
        }
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct NativeBodyPoint
    {
        public float X;
        public float Y;
        public float Z;
        public float Visibility;
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct NativeBodyArm
    {
        public float Angle;
        public float Bend;
        public float Visibility;
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct NativeBody
    {
        public const int LandmarkCount = 33;

        public float Presence;
        public NativeRect Box;

        [MarshalAs(UnmanagedType.ByValArray, SizeConst = LandmarkCount)]
        public NativeBodyPoint[] Landmarks;

        [MarshalAs(UnmanagedType.ByValArray, SizeConst = LandmarkCount)]
        public NativeBodyPoint[] WorldLandmarks;

        public float PositionX;
        public float PositionY;
        public float Lean;
        public NativeBodyArm LeftArm;
        public NativeBodyArm RightArm;
        public int Feedback;
        public float TrackedSeconds;
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct NativeBodyTrackingResult
    {
        public int Status;
        public NativeBody Body;

        public static NativeBodyTrackingResult Empty()
        {
            return new NativeBodyTrackingResult
            {
                Body = new NativeBody
                {
                    Landmarks = new NativeBodyPoint[NativeBody.LandmarkCount],
                    WorldLandmarks = new NativeBodyPoint[NativeBody.LandmarkCount],
                },
            };
        }
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct NativeFaceRecognitionResult
    {
        public int Status;
        public uint PersonId;
        public float Similarity;
        public float RememberProgress;
        public NativeRect Face;
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct NativeHeartRateResult
    {
        public int Status;
        public uint Bpm;
    }

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    internal delegate void NativeLogCallback(int level, IntPtr message, IntPtr userData);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    internal delegate void NativeEmotionsResultHandler(IntPtr result);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    internal delegate void NativeEyeTrackingResultHandler(IntPtr result);
}
