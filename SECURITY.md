# Security

## Reporting a problem

Please **do not open a public issue** for a security problem. Use GitHub's private reporting instead: on the repository's
[Security tab](https://github.com/j-mathes/UltraGate/security) choose **Report a vulnerability**. Say what you found, how to reproduce it, and which version
of UltraGate it is (the footer and the ABOUT tab show it). You will get an answer as soon as it can be given, and a fix and a credit (if you want one) once the problem is understood.

## What counts

UltraGate is an audio plug-in and a Standalone application. It makes no network requests, runs no code from files, and has no accounts or licence checks in its release builds.
Where a problem could matter:

- **Files from other people.** Presets (`.ugpreset`), banks (`.ugbank` and bank folders) and sessions are read by the plug-in. A file that crashes the host, hangs it, reads or
  writes outside the presets folder, or makes the plug-in do something it should not, is a security problem.
- **The installer.** A way to make it write outside the folders you chose, run something else, or leave something behind.
- **The build.** Anything in the build scripts or the CI workflows that would let a pull request run code with the project's credentials.

Crashes and wrong sound from your own files are ordinary bugs: please report them as [issues](https://github.com/j-mathes/UltraGate/issues/new/choose).

## Supported versions

Only the latest release gets fixes.
