# Patient monitor

The monitor opens alongside the records. **Hide monitor** and **Hide records** independently return space to the camera. **Records + care** restores the care controls. Hiding a panel never stops recording. Values come from the HumanPhysiology model and represent simulated estimates. This prototype has no clinical validation.

## Try a comparison

1. Choose **Pedestrian impact** at 40 km/h. Leave the monitor on **All available**, select **Compare** and **1 h**, then press **Play**.
2. Once care controls appear, advance **+10 m**. Send **Surgery** to Quinn and wait for care to complete. Advance **+10 m** again.
3. Compare the two pulse histories, then scroll to circulating blood, loss rate and cumulative loss. The model can change the ongoing rate while prior loss stays recorded. Select Manny or Quinn to change the primary trace.
4. Hover over a trace to inspect every channel at the same simulated time. Click to freeze and inspect, then use **Earlier** and **Later** to move through the record. **Go live** or right-click resumes following new samples. **Pause** stops the scenario itself.

The selected patient has a thick trace. The comparison trace has square markers. Isolated points indicate individual measurements. Gold ticks mark events. The strip above the traces shows the cursor time and most recent event. Both patients share a time axis and a scale within each channel. Each channel scales separately. **SIM** uses patient time, including delays and cold-exposure history. The scene clock measures the animation.

## Choose what to see

Open **All available** to change the care preset. The following equipment rules are illustrative game settings. They make no claim about professional practice in a particular jurisdiction.

| Preset | Modern metro scenario |
| --- | --- |
| Observer | Consciousness via **Check now** |
| First aid | Manual pulse, breathing and consciousness |
| Medic | Manual checks plus an intermittent cuff and temperature probe |
| Paramedic / ambulance | Continuous pulse and breathing, intermittent pressure and temperature, manual consciousness |
| ER / trauma | Continuous temperature, pulse and breathing, intermittent pressure, manual consciousness |
| Surgery / ICU | Continuous modeled pressure, pulse, breathing and temperature, manual consciousness |
| All available | All 17 model channels, including underlying physiology, regardless of simulated equipment |
| Custom | Restore a saved arrangement from its original care preset, subject to access limits |

**Check now** takes an observation for the selected patient. In **Equipment**, switch region or era for both patients, choose a 15, 60 or 300 second interval for intermittent instruments, and attach or disconnect individual sensors. The rural kit uses intermittent temperature and pressure. Remote and historic kits use manual observations only. Future currently shares modern instruments. Switching equipment never fills in past observations.

To try a gap, choose the ambulance preset, disconnect Quinn's pulse sensor, advance time, then reconnect. The last value is marked as old and the missing segment stays blank. A measured zero is still a number. All available is the sandbox model view, so switch back to an equipment preset to inspect sensor gaps.

Under **Channels**, turn individual rows on or off. Pin moves a row to the top group. Up and Down reorder rows in a group. **Save custom** writes one local preset to `Saved/MonitorLayout.txt`. Select **Custom / Restore saved** in the preset list to recall it after changing presets or restarting. The layout stores the base preset, visibility, order and pins. Sensor attachments and recordings stay separate.

## Data and limits

Direct estimates cover pulse, core temperature, systolic and diastolic pressure, breathing rate, consciousness, circulating volume, loss rate, cumulative loss, perfusion index, pain, oxygen delivery index, walking capacity, work capacity, initial loss, internal loss and external loss. Select **Loss** for the six linked volume and loss plots in the full view. Initial loss is already included in internal or external loss and in the cumulative total. See [measured falls and loss](M3.md). The loss rate sums active site rates. Consciousness is categorical. The oxygen delivery index is dimensionless. Independent electrical heart rate, ECG, a pulse waveform, oxygen saturation, capnography, invasive pressure signals and EEG remain unavailable.

The recorder keeps up to 32,768 samples and 256 event markers per patient in memory. Old entries are retired in batches. It samples at roughly half-second intervals at normal speed and records actual five-second model steps during manual jumps. Discontinuities, including the unobserved cold-exposure interval, are left open. Review windows span 30 seconds, 5 minutes, 1 hour or 24 hours, subject to retained history. **Replay**, **Reset**, changing a case or changing incident settings starts a new record. [Trial reports](Trials.md) keep a separate history.

## Observation practice

- **Run PhysiologyLab.cmd** opens the sandbox with the full model and a separate detailed record.
- **Run Learner View.cmd** limits access to the ambulance preset or lower and hides model records, care details and anatomical overlays.
- **Run Instructor View.cmd** starts with the same limits. In the preset menu, **Instructor reveal (logged)** temporarily unlocks the model. End the reveal to restore the prior layout. The Unreal log records both actions.
- To vary the ceiling on the Unreal command line, pass `-LabLearner` or `-LabInstructor` and `-LabRole=0` through `-LabRole=5` for the six care presets in table order.

These are local role previews. Learner reports contain the observation channels only. Anyone with local file access can still open the other reports.
