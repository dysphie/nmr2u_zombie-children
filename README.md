# [NMRiH2: Unchained] Zombie Children

A No More Room in Hell 2 mod that puts the zombie kids back in. They got cut, but the model is still in the game files.

![Zombie Children](docs/zombie-children.jpg)

It's a WIP. The game only has the body, without skin, clothes or hair, so I'm recycling stuff from the normal zombies and shrinking it until it more or less fits. Sometimes they look like tiny accountants, and their faces are kinda fucked up.


## Installing

1. Get [Unchained](https://github.com/dysphie/nmrih2_unchained) if you don't have it
2. Download `zombie-children.zip` from the [latest release](https://github.com/dysphie/nmr2u_zombie-children/releases/latest) and leave it zipped
3. In the game, go to **MODS > ADD MOD**, pick `zombie-children.zip`, press **INSTALL**
4. Tick **Zombie Children**
5. Press **ENABLE** when it asks. It asks because C++ mods can do anything to your PC, so look through the code first if you want

To update, do the same with the newer zip. Your settings stay. To remove it, select it in **MODS** and press **REMOVE**.


## Playing

Start a match and some of the zombies will be kids. It's 15% by default, and you can change that in the mod's settings. They die fast and don't grab you.

Everyone on the server needs the mod.


## What's missing

- Real skin and clothes. If you can make some, please do
- Hands, which are just dark cloth for now
- Blood on the skin
- I haven't tried it with other people yet, so that might be broken


## Building

This is only for changing the code. You need Visual Studio C++.

1. Clone [nmrih2_unchained](https://github.com/dysphie/nmrih2_unchained) next to this folder
2. Run `build.bat`, which makes the `mod.dll`


## License

Do whatever you want with it as long as you don't make money from it. The long version is in [LICENSE](LICENSE).
