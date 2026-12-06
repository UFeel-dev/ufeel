# Docker on Windows

> [<- Back to README](../../README.md)

There is no Docker image for Windows. Windows containers need Windows Pro, Enterprise or Education with Hyper-V, Docker Desktop switched to Windows containers, and an image of several gigabytes with Visual Studio Build Tools. This is too restrictive for a build environment, so Windows builds natively from Git Bash with the tools listed in the [Windows requirements](../../README.md#windows-1), and the CI installs the same tools on its Windows runner.
