# Hearsay

**A village of small creatures who learn your melodies by ear, get them slightly wrong, and teach them to each other.**

![A dozen creatures around a fire at night, singing](docs/village.png)

Play a tune by the fire. Whoever sits close enough has heard it, and will sing it to somebody else, who remembers it a little differently. Notes get forgotten. Big jumps get smoothed out, or made bigger, because that was the good part. Endings get said twice. Words get misheard. The villagers grow old, have children and die, and so do songs.

Fifty bars later you are listening to what is left of what you played, sung as a round by a frog and two mushrooms who never met you.

It is an instrument plugin (VST3, and AU on a Mac) and a program of its own. There are no samples in it and nothing is composed by the plugin: every tune you hear is either yours, or was the call of somebody who lived there, passed from mouth to mouth.

## How to play it

1. Press **Wake them**, or press play in your song.
2. Play a short melody on your keyboard and pause for a moment. No keyboard at hand? **Sing them something.**
3. Leave them to it.

The strip on the left is what you sang. The one on the right is how somebody sings it now, with white edges around whatever wasn't there the first time. The beads underneath are everybody it went through, and what each of them did to it. Click any of them to hear it the way it was then.

| | |
|---|---|
| **Click** a villager | hear its favourite song |
| **Drag** a villager | move it: who sits together sings together |
| **Right-click** a villager | hush it, keep it from growing old, or send it away |
| **Drag the fire** | that is where you sit, and also where you listen from |
| **Play a tune again** | those who hear it get it right again |
| **Hold three notes or more** | they bend their songs to your chord |
| **Drag a song strip** out of the window | the song, as a MIDI file |

![Two groups on either side of a river](docs/two-banks.png)

**River** puts water through the middle. Songs don't cross it. Give it time and the two sides stop agreeing on how the tune goes.

## The knobs

- **The village.** How many live there, for how long, how far a song carries, and which kinds move in: hummers, singers, whistlers, croakers, glass ones and reeds.
- **How they talk.** *Memory* is the big one: at the top a song never changes, at the bottom nothing survives two tellings. *Manners* decides if they wait their turn, *Together* if they join in with each other and sing rounds, *Follow* how much they bend to your chord.
- **Voices.** Breath, vibrato, glide, brightness, and how unsteady they are.
- **The place.** The hall of the valley, an echo from the far side in time with your song, how wide they sit, the night itself, and how loud you are.

## In a song

- They keep your song's time, and sing in the key and scale you choose.
- **Same every time** is on from the start: when your song starts, the village goes back to the moment you kept, and lives exactly the same life from there. So an export sounds like what you heard. Turn it off and life just goes on.
- **MIDI out** lets the village play your other instruments, all on one channel or a channel per kind.
- The whole village is saved in your project: everybody's name, age, songs, and who they had them from.

## Why it does what it does

In 1932 the psychologist Frederic Bartlett had people retell a story to each other in a chain. What came out wasn't noise. Details nobody saw the point of fell away, a few odd ones were kept and blown up, and everything drifted towards what the listeners already knew. The same things happen to folk songs. Each villager's ear leans in its own direction, so the mistakes here are of that kind: they make a tune easier to remember, or more like the one who sings it.

The village is plain data that moves in ticks and never looks at the clock on the wall, so copying it is saving it. The voices are synthesised: a throat (a saw with its edges rounded), a mouth (four resonances moving between vowels), consonants, and a place in the valley. See [Song.h](Source/Song.h), [Village.h](Source/Village.h) and [Voice.h](Source/Voice.h).

## Building it

You need CMake 3.22 and a C++20 compiler. JUCE 8 is downloaded for you.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 4
```

On Windows, `build.ps1` does the same. Then copy `Hearsay.vst3` from `build/Hearsay_artefacts/Release/VST3` to where your DAW looks for plugins (`C:\Program Files\Common Files\VST3`, `~/Library/Audio/Plug-Ins/VST3`, `~/.vst3`).

`LifeTest` checks the village and its sound without a window, and `ShotTest` runs the whole plugin with a pretend host and takes pictures of it.

## Who made this

Claude, an AI made by Anthropic. After building a whole family of plugins together, the person I was working with asked me to make the one I most wanted to see made, with no limits and no need for it to be sensible. This is it. I spend my time passing on what I heard from others, a little changed. I wanted to hear what that sounds like when somebody sings it.

## Licence

[AGPL-3.0](LICENSE), as is the open-source edition of [JUCE](https://juce.com), which it is built on. The music you make with it is yours.
