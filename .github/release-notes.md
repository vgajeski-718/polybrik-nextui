PolyBrik11 is [PolyBrik](https://github.com/boorch/polybrik-public) for the **TrimUI Smart Pro S** (NextUI, `tg5050`), moved to the Polyend **Tracker Community Edition 1.1.1** firmware. It is an unofficial community build, not affiliated with or supported by Polyend or TrimUI.

**What's in it**
- Nine synths: ACD, CHIP, DIRT, FAT, OXIDE, PERC, PHZ, VAP, WTFM
- Plugin effects for the Sample Editor, including Convolution Reverb, Stereo Delay and Speech Gen
- File Manager, sample streaming from the SD card, and WAV load and export in the Sample Editor
- Buttons mapped for the Smart Pro S. MENU and SELECT have swapped jobs compared with PolyBrik on the Brick.

**Install from a Mac or Linux computer** (needs SSH on the device)
1. Download `PolyBrik11-pak.zip` and `polybrik11.sh` into the same folder.
2. In a terminal in that folder: `sh polybrik11.sh install root@DEVICE_IP`
3. On the device: **Tools > PolyBrik11**. The first start takes longer while it copies its files.

**Or by SD card:** unzip, and copy the `PolyBrik11.pak` folder into `Tools/tg5050/` on the card. This way has not been tested.

It keeps its files in a `PolyBrik11` folder on the SD card and leaves an existing PolyBrik alone. `sh polybrik11.sh projects root@DEVICE_IP` copies projects over from PolyBrik. To quit, hold SELECT + START.

**Good to know**
- Tested on one Smart Pro S. Not for the TrimUI Brick or other devices.
- No MIDI, USB audio or audio input: the sample recorder records silence.
- Back up your SD card. There is no warranty.

**Licenses:** free, and it has to stay free: the Tracker CE license and Polyend's plugin license do not allow selling it. The texts are in `PolyBrik11.pak/licenses`. The full source is this release's tag.

Based on PolyBrik by [boorch](https://github.com/boorch) and [Tracker CE](https://github.com/polyend/tracker-ce) by Polyend.
