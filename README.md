# ComputerGraphicGameProject



**Computer Graphics coursework by ZhangTong**

Press `F8` to visit the Dusk Monolith Clearing, which has two dinosaurs and a denser pine forest.



**Build and run**

The project uses C++17. In the Visual Studio 2022 Installer, select **Desktop development with C++**, the MSVC v143 toolset and the Windows 10 SDK.



**Controls**



| Input               | Action                                                                 |
| ------------------- | ---------------------------------------------------------------------- |
| `W`, `S`            | Move forwards or backwards                                             |
| `A`, `D`            | Strafe left or right                                                   |
| `Shift`             | Hold while moving to sprint                                            |
| `Space`             | Jump                                                                   |
| Mouse or arrow keys | Turn and look up or down                                               |
| `F3`                | Switch between first and third person                                  |
| Left click          | Aim at a nearby dinosaur and click to hit it. Obstacles block the hit. |
| `E`                 | Hit all dinosaurs in range without aiming                              |
| `R`                 | Return to the starting position and reset the dinosaurs                |
| `F7`                | Load or restart the Sunlit Courtyard                                   |
| `F8`                | Load or restart the Dusk Monolith Clearing                             |
| `Esc`               | Exit the game                                                          |

The dinosaurs stay in place. Walk up to one to see it turn and attack. From the starting position in the courtyard, press `E` three times, pausing between hits to see the animations. The first two hits trigger a roar and the third triggers the death animation. Press `R` to try again.



**Recording performance**

Press `F5` once and check for `REC[F5]` in the title bar. Walk through the level, then press `F5` again before exiting. The game writes `perf_frames.csv` to the current working directory, replacing any previous recording there.

The columns are `Frame`, `FrameMs`, `FPS` and `DrawCalls`. Frame time includes the wait for vertical synchronisation.
