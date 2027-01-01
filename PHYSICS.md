# How Alien Radar 24G works, in plain words

**English** · [Español](FUNDAMENTOS.md)

**In one sentence:** it shouts with a radio wave, listens for the echo and works out how far away the echo came from.

![The wave goes out, bounces off a person and comes back](docs/img/eco-en.svg)

## 1. A very short wave

The radar works around 24 GHz, ten times the frequency of 2.4 GHz Wi-Fi. Its wave is ten times shorter: about **12 mm** instead of 12 cm. That lets very small antennas work: they are the two gold squares on the module. One sends, the other listens.

## 2. The echo is too fast for a stopwatch

The wave travels at the speed of light. If you are 2 metres away, the echo is back in **13 nanoseconds**. So the radar does not time it directly. It keeps changing the pitch of the wave, like a siren going up. When the echo arrives, the siren is already on a higher note. **The bigger the difference between the two notes, the farther away you are.** This is called FMCW radar.

## 3. Why it notices movement

Walls and furniture send echoes too, but theirs do not change. Yours does: moving just **3 mm** towards the radar shifts the echo by half a wave. That is why even a small movement shows up.

## 4. Why it goes through a door

Dry wood and plastic let part of the wave through. The wave crosses the door twice, out and back, so the echo arrives weaker. Metal reflects it. Water absorbs it, so a damp or thick wall is much harder. I have only tested one indoor door.

## 5. Why it gives no direction

It has a single receiving antenna, like listening with one ear: it knows how far, not where. Knowing the direction takes several. That is what the 360° radar is for.

## How is this different from Fresnel Guard?

[Fresnel Guard](https://github.com/adriancubasalvarez/fresnel-guard) uses two boards and notices the **shadow** of whoever crosses between them. This one uses a single device and listens for the **echo**.
