# Third-party notices

Constellation's own code, sounds and artwork are © ECHOSCAPE (MIT, see `LICENSE`).
It is built with the following MIT-licensed code:

| Component | Used for | Licence | Copyright |
|---|---|---|---|
| MPC Plugin Builder SDK framework (`desktop/framework/`) | plugin base class, VST2-style ABI header, resource helpers | MIT (`desktop/framework/LICENSE-mpc-plugin-builder-sdk.txt`) | © 2026 inMusic Brands, Inc. A small desktop hook was added to `mpc_resources.h` (marked `MPC_DESKTOP`). |
| [CLAP](https://github.com/free-audio/clap) 1.2.10 | CLAP plugin API | MIT | © 2021 Alexandre Bique |
| [clap-wrapper](https://github.com/free-audio/clap-wrapper) | turns the CLAP into a VST3 | MIT | © 2022 defiantnerd and contributors |
| [VST 3 SDK](https://github.com/steinbergmedia/vst3sdk) 3.8.0 | VST3 interfaces | MIT | © Steinberg Media Technologies GmbH |

The CLAP SDK, clap-wrapper and the VST3 SDK are downloaded at build time and are not stored in this repository.
The built plugins in `dist/` contain compiled code from all of the above.

VST is a registered trademark of Steinberg Media Technologies GmbH.
