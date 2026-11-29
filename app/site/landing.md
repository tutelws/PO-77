# PO-DRM

PO-DRM turns the M-VAVE FM-1 into a drum machine: eleven synthesized instruments on the black keys, a 16-step
sequencer with pattern chains, parameter locks and per-step rolls, and a performance mode that records the effects
you play onto the steps.

This is version {{VERSION}}, an early one: it has run in the simulator and the emulator, and is being tried on the
FM-1 now. You install it at your own risk, and the installer can put M-VAVE's own firmware back.

- [Install](install/) it from Chrome or Edge, with the FM-1 connected by USB.
- [Download {{PKG}}](firmware/{{PKG}}) to use the command-line installer: `python3 tools/fm1_install.py {{PKG}}`.
- The [Source](https://github.com/tutelws/fm1-op-69) is under GPL-3.0. It's built on fm1-base and felucca-bsp, which
  come from Felucca by Leo Kuroshita, Hügelton Instruments.

M-VAVE and FM-1 are trademarks of their owners. PO-DRM is not affiliated with M-VAVE.
