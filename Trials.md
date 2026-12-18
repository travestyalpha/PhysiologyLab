# Trial reports

The lab records simulated patients. The care model has no clinical or assessment validation. Keep the reports out of real patient care and competency decisions.

## First comparison

1. Choose **Pedestrian impact**, 40 km/h. Before Play, click **Endpoint** twice to select **60 min**. Leave automatic response off.
2. Press **Play**. When care is available, advance **+10 m**, send **Surgery** to Quinn and wait for the animation to finish. Press **+1 h**. The observation stops at 60 minutes after onset.
3. Review the two patients in the debrief. **Open report + replay** opens the self-contained report in your default browser. Pick a signal and use Replay, the slider or the step buttons. **Print / PDF** prints the selected plot, summary tables and events. No server or network connection is needed. JavaScript must be enabled.
4. Back in the debrief, select **Other delay** and **Compare delays**. Compare two copies of Quinn at the first dispatch. **Original trial** returns to the original record. **Back to lab** keeps the snapshot available. **New setup** releases it.
5. **Saved trials** builds a local list for the current view. Select a case to reopen an earlier report, even after restarting Unreal.

## Trial rules

- **Play** starts one run. Pause and resume keep its ID. The endpoint locks on Play. The default **Handoff** finishes only when you click **Finish handoff** after the incident settles and any ongoing care finishes.
- Timed options are 10 minutes, one hour and one day, counted separately from each patient's onset. A time jump or responder delay stops at the horizon. A cold exposure includes the earlier cooling history on the patient clock. A terminal model state ends that patient's samples. The observation can still complete.
- **Stop trial** saves a stopped record. Reset, Replay, case or incident changes, and a normal session exit interrupt an unfinished trial. **Replay** in the scene starts a new simulation. Chaos contacts can vary. **Replay** in the report reads saved samples and never reruns physics.
- A write error leaves the record available for **Retry save**. Resolve storage permissions or free space before retrying. Each audience is published through a staging folder. A completed bundle is kept intact. An abrupt kill can leave only a start receipt. The next launch of that role records an interruption with a recovery timestamp and no fabricated observations. There is no mid-run crash checkpoint.
- The recorder holds 65,536 points per patient separately from the rolling monitor. Exceeding this limit produces a failed record. Manual jumps sample at five-second intervals. Normal playback samples about twice per simulated second. Checks, equipment changes, care, onset and closure can add same-time samples. A manual day jump fits in a fresh record. Very long sessions at normal speed can hit the limit.

## Reading the results

Each record lives under `Saved/Trials/<audience>/<run ID>/`. In the report, times use the patient clock and the displayed precision can round two nearby times to the same label. The original values are retained in the exports.

| File | Purpose |
| --- | --- |
| `report.html` | Offline replay, selected trend, summary statistics with timestamps, observations, actions and review notes. |
| `record.json` | Versioned machine record. Each track has sample rows in the order defined by `rowLayout` and `channels`. Full records include model state, interventions, sites, first dispatch and provenance when available. |
| `samples.csv` | Same rows with an A or B track key, time in seconds, segment flag, six source codes, observation mask and named channels. UTF-8. Empty cells mean no reading. |
| `complete.txt` | Index receipt with run ID, start time, case, completion status and comparison flag. |

The source codes describe pulse, core temperature, two pressures, breathing and consciousness in that order. N means unavailable, M manual, S sensor, C cuff, P probe, X disconnected and A full model. Observation bits start at bit zero for pulse. Model estimates remain available to the full record when an instrument is disconnected. Measured zero stays distinct from an empty cell. Consciousness codes 0 through 4 represent alert, impaired, confused, unresponsive and dead.

The plot uses a solid line for A and a dashed line for B. Points mark intermittent readings. A new segment breaks continuity. The slider uses recorded timestamps and selects the last sample at each timestamp. Both raw files keep simultaneous samples in order. A difference requires matched times. Missing and terminal data are never extrapolated. Summary columns show first, minimum, maximum and last available samples. The first sample may precede injury.

## What the comparison holds fixed

The ordinary run compares Manny and Quinn. The [fall experiment](M3.md) also supports two copies of Quinn. The delay experiment in the debrief uses two copies of the same Quinn snapshot, a new ID and a link to the parent. Both copies receive the first requested team on identical integration boundaries. Only delay changes. Choices are 0, 5, 20 and 60 minutes. The experiment allows 4.5 seconds for the responder animation, excludes later calls and follows both copies for 70 minutes from dispatch. This is a controlled model experiment. The original live scene has its own frame timing and subsequent decisions.

Create the comparison before starting another run. Saved reports support recorded trend replay after restart. Loading a saved branch into a new 3D scene remains future work. Seed zero identifies the deterministic authored model with no random draws. The scene solver runs independently. In Physics mode, recorded fall contacts feed provisional injury rules. Full fall reports offer a separate **Replay impact** control for joint motion, timing and contact details. The current schema is `physiology.trial/3.0`. Read `channels` for the signal order. The three additional loss channels follow the original fourteen. Older reports keep their embedded viewer.

## Audience and evidence

**Sandbox** writes a full record. **Learner** writes observations only. A learner receives six possible channels, with only measured values populated. **Instructor** writes separate Instructor and Learner folders for the main run. Revealed readings and private findings stay out of the learner projection. Use logged instructor reveal to view the full record and compare delays. Model comparisons are private to the full view. Share only the intended learner folder. The role previews share a local filesystem and provide no account-level security.

Full reports link one study for context, scoped to the case. The code for the scenario, model and observations is in [cases](Source/PhysiologyLab/PhysiologyLabCases.cpp), [impact settings](Source/PhysiologyLab/LabImpact.cpp), [physiology](Plugins/HumanPhysiology/Source/HumanPhysiology/Private/HumanPhysiologyModel.cpp) and [monitor](Source/PhysiologyLab/LabMonitor.cpp). No guideline jurisdiction, protocol edition or independent reviewer has been assigned.

| Case | Question for review | Source |
| --- | --- | --- |
| Fall | How does posture affect standing-height hip impact? | [Lim and Choi](https://pubmed.ncbi.nlm.nih.gov/32346772/) |
| Cold | What was measured in a limited-insulation experiment? | [Wet clothing and cold exposure](https://pubmed.ncbi.nlm.nih.gov/25712295/) |
| Occupant | How do population comparisons differ from individual injury predictions? | [Driver air bags and fatality](https://pubmed.ncbi.nlm.nih.gov/12003882/) |
| Motorcycle and limb injury | What did observers find in extremity trauma cases? | [Prehospital extremity trauma](https://pubmed.ncbi.nlm.nih.gov/37596184/) |
| Bicycle | Which hand and wrist injury patterns were observed in mountain biking? | [Prospective biking study](https://pubmed.ncbi.nlm.nih.gov/24426956/) |
| Pedestrian, chest and torso trauma | How well do vital signs reflect estimated blood loss? | [Trauma registry comparison](https://pubmed.ncbi.nlm.nih.gov/21349628/) |
| Burn | What was the scope of the cooling outcomes study? | [Burn registry cohort](https://pubmed.ncbi.nlm.nih.gov/26808839/) |
| Impalement | How limited is transfer from one shoulder and chest case to an arm case? | [Case report](https://pubmed.ncbi.nlm.nih.gov/2350156/) |

For software verification, run the setup test suite and review [trial tests](Source/PhysiologyLab/LabTrialTests.cpp). The checks cover record consistency and application behaviour. The studies above supply no validation of this software.
