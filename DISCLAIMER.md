# Disclaimer

> [<- Back to README](README.md)

UFeel estimates emotions, gaze, gestures, speech, identity and stress from a camera, a microphone and a heart-rate sensor. These estimates can be wrong, and are less reliable for some people than for others.

## What changes the result

- **Camera readings** depend on the light, the camera, the distance, glasses, a mask or hair over the face, and the person.
- **Emotions** describe how a face looks, not what someone feels. People and cultures show emotions differently.
- **Speech** depends on the microphone, background noise and accent.
- **Heart rate** depends on the sensor, its contact with the skin and movement.

UFeel does not guarantee correct detection, real-time performance, the same results on every device, or results free of bias.

## Meant for

Games, research, prototypes, experimental interaction, and other software where a wrong reading does no harm.

## Do not use it for

- medical or psychological diagnosis, treatment or monitoring
- vehicles, emergency response, or anything where an error could hurt someone, cost a lot of money or have legal consequences
- weapons or military systems
- decisions about a person, such as hiring, grading, policing or credit

If you are not sure about your use, open an issue or write to [ufeel.dev@gmail.com](mailto:ufeel.dev@gmail.com).

## If you ship UFeel in your product

- Test it with your hardware and with varied people.
- Keep a way to play without each sensor.
- Tell your players what is read, ask before opening the camera and microphone, and follow the privacy laws that apply. Faces and heart rates are sensitive data.

The software comes without warranty, as the [license](LICENSE) says.
