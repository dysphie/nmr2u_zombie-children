# [NMRiH2: Unchained] Zombie Children

A No More Room in Hell 2 mod that puts the zombie kids back in. They got cut, but the model is just sitting there in the game files.

![Zombie Children](docs/zombie-children.jpg)

It's a WIP. The game has the body and that's about it, no skin, no clothes, no hair. So I'm recycling stuff from the normal zombies and shrinking it until it kinda fits. Sometimes they look like tiny accountants. The faces are kinda fucked up too. Whatever, it works.


## Installing

1. Get [Unchained](https://github.com/dysphie/nmrih2_unchained) if you don't have it
2. Download `zombie-children.zip` from the [latest release](https://github.com/dysphie/nmr2u_zombie-children/releases/latest). Don't unpack it
3. In the game, go to **MODS > ADD MOD**, pick `zombie-children.zip`, press **INSTALL**
4. Tick **Zombie Children**
5. Press **ENABLE** when it asks. It's a C++ mod, so it can do anything to your PC. The code is right here if that bothers you

Updating is the same thing with a newer zip, and your settings stay. To get rid of it, select it in **MODS** and press **REMOVE**.


## Playing

Start a match, some of the zombies are kids now. 15% by default, there's a setting for it. They die fast and don't grab you.

Everyone on the server needs the mod.


## What's missing

- Real skin and clothes. If you can make some, please do
- Hands. They're just dark cloth
- Blood on the skin
- Haven't tried it with other people yet, might be broken


## Building

Only if you want to change the code. Needs Visual Studio C++.

1. Clone [nmrih2_unchained](https://github.com/dysphie/nmrih2_unchained) next to this folder
2. Run `build.bat`. You get a `mod.dll`


## License

Do whatever you want as long as you don't make money from it. Long version in [LICENSE](LICENSE).
