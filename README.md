# PhysiologyLab

**[1.0 · Three guided comparisons](M5.md)** · Press **1**, **2** or **3** for a matched fall, external bleeding or cold exposure. Press **F** to finish and export, then **O** for offline replay. **S** opens the experimental sandbox from the chooser.

**[Portable plugin](M4.md)** · Add HumanPhysiology 1.0.0 to a compatible Unreal project. [DistrictDemo](Examples/DistrictDemo) compares three levels, armour, healing and save/load in a standalone Windows example. [HumanMonitor](Plugins/HumanMonitor) is optional.

**M3 · [Measured falls and blood loss](M3.md)** · Compare the same mannequin on two surfaces, inspect a recorded impact and follow loss through care. Use **Run Fall Benchmark.cmd** after setup for 12 paired experiments.

**M2 trial reports** · [Try a timed trial and compare response delays](Trials.md). Review recorded observations, replay a saved trend and open the printable local report from **Saved trials**.

A Windows Unreal Engine 5.8.4 lab for comparing two simulated patients. Run the same incident with Manny and Quinn, send a responder to Quinn and inspect the changes over time. The [HumanPhysiology plugin](Plugins/HumanPhysiology) is the reusable part. The [lab](Source/PhysiologyLab) supplies scenes, controls, a responder and injury visualization.

**M1 · [Graphical patient monitor](Monitor.md).** Compare synchronized vital trends, review readings, select equipment and save a custom channel layout. Falls support measured and authored cases. All response curves are provisional. Neither injury predictions nor care outcomes have clinical validation. Keep real patient care and competency decisions outside this prototype.

## Start on Windows

1. Install Unreal Engine 5.8.4 with Templates and Feature Packs, the bundled Python and Editor Scripting plugins, and a compatible Visual Studio C++ game development toolchain with Windows SDK. Use a short writable checkout path.
2. Clone the repository. If UE is outside the default Epic Games installation, set the environment variable `UE58_ROOT` to the UE_5.8 installation directory.
3. Review and run **Setup PhysiologyLab.cmd**. It copies 29 files from your local template installation, compiles the editor target, generates two lab materials and runs the automation suites. Check `Saved/Logs` if setup fails. The checkout contains source only. Engine files, assets and binaries stay local.
4. Run **Run PhysiologyLab.cmd**. Alternatively, open the project and press Play. Choose a guided case or press **S** for the experimental controls.

For a console run, use PowerShell from the repository root.

```powershell
.\Setup\Prepare.ps1 -Test
```

## First experiment

For manual setups, press **S** from the case chooser. Select **Fall from height**, 2.5 m, concrete, and **Left side**. Press **Play**. Orbit with left drag, pan with right drag and zoom with the wheel. Select **Both** or focus on either mannequin. **Hide labels** leaves the red injury surface visible. Once the bodies settle, send a paramedic to Quinn. Use **All stats** to compare the two histories. Try **Replay** with a different surface.

**Replay** runs a new simulation. In Physics mode, observed contacts determine provisional findings. Choose **Authored case** to specify the injury and site. For an unchanged replay, open the recorded report and use **Replay impact**. Live frame timing and speed affect the solver. The lab has no calibrated tissue failure model.

## Existing cases

| Group | Current coverage |
| --- | --- |
| Fall and exposure | Adjustable fall, wet cold and contact burn |
| Road | Four belt and airbag combinations on a sled, motorcycle, bicycle and pedestrian |
| Local injury | External bleeding, stab, retained object and two projectile presets |

One animated responder represents four levels of care in the same scene. Treatment flags and estimated vital signs support comparison. The scenario clock and physiology clock can advance at different rates. Road events and local injuries are staged. The prototype does not model a deforming car, projectile trajectories or diagnostic imaging.

## Use the component elsewhere

Copy `Plugins/HumanPhysiology` from a source checkout into the Plugins directory of a compatible C++ project. Rebuild its editor target and enable Human Physiology. Add **Human Physiology Component** to an actor. The [component API](Plugins/HumanPhysiology/Source/HumanPhysiology/Public/HumanPhysiologyComponent.h) exposes injury, treatment, time and state operations. The [model](Plugins/HumanPhysiology/Source/HumanPhysiology/Public/HumanPhysiologyModel.h) defines the records. Your game controls movement, inventory and access to information.

## Checks and contributions

The suite includes [three component tests](Plugins/HumanPhysiology/Source/HumanPhysiology/Private/Tests/HumanPhysiologyTests.cpp), [four comparison tests](Source/PhysiologyLab/PhysiologyLabTests.cpp), [five monitor tests](Source/PhysiologyLab/LabMonitorTests.cpp), [five trial tests](Source/PhysiologyLab/LabTrialTests.cpp) and [six physics and loss tests](Source/PhysiologyLab/LabFallTests.cpp). [Six portability tests](Plugins/HumanPhysiology/Source/HumanPhysiology/Private/Tests/HumanHostTests.cpp) and [three release checks](Source/PhysiologyLab/LabReleaseTests.cpp) bring setup to seven groups (32 checks). They check software behaviour. Independent real-world comparisons remain future work.

Keep generated and vendor files out of commits. Setup creates a local, ignored `Config/DefaultEngine.ini` because Unreal can add device credentials at startup. Edit the [clean map template](Setup/DefaultEngine.ini.example) for shared defaults. Existing local settings are preserved on reruns. Include the incident, settings, build version and reproducible steps with a bug report. Use synthetic cases only.
