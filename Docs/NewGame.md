# The New Game

This document describes the process of porting the old DOS game to Windows.

If you want to skip the archaeology and play the Windows version, head straight to [Desperabis-Game-DX11.exe](../Bin/Desperabis-Game-DX11.exe) in the [Bin folder](../Bin). It's not an installer, just an executable with the game assets built in, ready to run on Windows 11. Although I've carefully tested it, you use it **at your own risk**. The full source code and a Visual Studio 2026 solution are included, so you can also build it yourself.

Porting the full game would have been much easier if I still had the old Pascal source code. Unfortunately, I don't. All I had left were the released game binaries.

## How the New Game Effort Started

It all started with reverse engineering the game assets for a localization effort (see the [localization chapter](Localization.md) for details). I then started writing a dedicated renderer for the old assets, using DX11 and modern shaders to mimic what the old software rasterizer was doing. Soon I had a level viewer and even an OpenXR version that let me explore the old levels at room scale on a Quest VR headset.

Naturally, looking at the levels wasn't enough. I wanted to run the game code as well!

### Previous Approaches to Running Game Code

I explored the following options:

1. **Decompile the game with [Ghidra](https://github.com/NationalSecurityAgency/ghidra), then compile the output as C.**
   That sounds convenient until you look at the output. Here's an illustrative example of unannotated Ghidra-style pseudocode, a verbatim export from the game:

   ```c
   iVar1 = param_1 * 0x36 + 0x823c;
   if (*(short *)(iVar1 + 10) == 1000) {
     *(undefined *)(iVar1 + 7) = 3;
     FUN_1e48_1b45(*(undefined2 *)(iVar1 + 12));
   }
   ```

   Valid-looking syntax, but not much explanation. Apparently, `iVar1` is the base pointer to each game object inside the update loop. Recovering what all those offsets and functions mean is still a lot of manual work, especially where gameplay logic and direct graphics-memory access are intertwined. This attempt was before AI coding assistants became commonplace.

2. **Run the game in a custom version of DOSBox.**
   I checked out the DOSBox source code and modified it to send game-object states to a separate process. The new renderer sat at the other end, listened for changes and translated them into its own representation. This worked in principle, but shipping a modified DOSBox alongside the renderer wasn't the standalone port I had in mind.

3. **Build a 486 virtual machine to execute the old DOS code.**
   I didn't explore this option further. It looked like a lot of work with an uncertain outcome.

A bit frustrated, I left the project untouched for about two years. Then I came across other projects that inspired me to try a different approach.

### Restoring the Game Code with Ghidra and AI

Ghidra's pseudocode is hard for me to read, but that doesn't mean AI can't help navigate it. I still remembered quite a bit about the memory layout, gameplay behavior and internal tricks. With that context, it was amazing to see how AI could piece together the concepts and build on them step by step.

The goal wasn't to recover source code that would compile into a byte-for-byte identical DOS executable. I wanted to reconstruct the old gameplay logic and have it drive the new renderer.

This wasn't a one-shot conversion. We worked through the code function by function, always considering how it would fit into the new version. That part was a lot of fun: reviewing each restored function brought back good memories. I was surprised by how quickly AI could reason about the context, arriving at observations along the lines of: "This variable slows the player down, so perhaps the current surface is water."

#### My Takeaway from Working with AI

I used AI to restore the full gameplay code and rarely intervened in its design decisions. Looking at the result, there are plenty of decisions I don't like, but my priority was getting the game running.

I also noticed that the model repeatedly crossed architectural boundaries I had intended to keep intact. For instance, it started adding checks along the lines of `if (level == 20 && objectIndex == 35) ...` deep inside the core renderer, which shouldn't know anything about specific levels or game objects. Apparently, separation of concerns is easier to maintain when nobody is in a hurry. I reverted most of those changes, but some still made it into the final version.

My takeaway: define the architectural boundaries clearly and enforce them from the start. Then again, this is a pet project, so I made pragmatic compromises to get it running.

Overall, though, I was blown away by how much AI helped make sense of the old code. I wouldn't have imagined being able to restore the full game this way.
