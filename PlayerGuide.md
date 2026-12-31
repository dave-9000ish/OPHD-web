# OutpostHD Player Guide

A brief guide to playing OutpostHD.

## Starting Out

Choose **Tutorial** below **New Game** for a guided start on a Mars-like planet. Follow the gold outlines around the tools and map tiles. **Show tile** brings the target back into view. **End tutorial** lets you keep playing the same colony freely.

Press **F2** to save at any point. Enter a name and click **Save**. To resume, choose **Continue** on the main menu, select your colony and click **Load**. A save made during a lesson resumes that lesson. Once the first crew is working and the smelter produces materials, the colony continues as a regular game. Browser saves stay in that browser, so use **Export Saves** to keep a backup.

In **New Game**, choose **Survey sites** to compare up to three locations. Site 1 is the strongest suggestion. Select a number below the map or on the minimap to see the colony layout. Gold outlines mark ore with a route to the starting smelter. The blue circle on the minimap shows where robots can work once the Command Center is ready.

The starting smelter serves two mines. The survey favors short routes and a good supply of both common metals and common minerals across those two mines. A metals-rich vein can complement a minerals-rich one. For an **Excellent** rating, the first levels together must hold at least 80 turns of each common ore at the two mines' combined production rate. Richer veins last longer at the same mining rate.

**Details** shows first-level ore reserves and estimated truck needs for the two lowest-cost routes. Deeper levels can have a different mix. Each mine comes with one truck. Keep the routes open as you build. Landers, tubes and other structures can block trucks, and working robots can temporarily force detours.

Avoid landing colonists before you can support them, or before you have a use for them, but not so late that they die in a colony ship de-orbit.

You'll need a CHAP to support the operation of many other structures. Be aware that it takes resources to run the CHAP, so if you completely run out of resources you may be in a difficult spot. Early on, you can gain extra resources by bulldozing landers to reclaim the materials.

## Morale & Civic Amenities

As your colony grows, colonists expect **Civic Amenities** to scale with total population:
- **Parks:** 1 operational Park per **85** colonists
- **Recreation Centers:** 1 operational Recreation Center per **125** colonists *(unlocked via research)*
- **Commercial:** 1 operational Commercial facility per **140** colonists *(unlocked via research)*

Each missing operational amenity incurs a **-2** morale penalty per turn (**Civic Amenities Shortage**, capped at **-10**).

## Key Bindings

F1: Reports view

F2: Save Game

F3: Load Game

F10: Show debug info

PAGE UP: Go up one level

PAGE DOWN: Go down one level

HOME: Go to surface

END: Go to max depth level

ENTER: End turn

ESCAPE: Cancel edit mode.

W / A / S / D: Move one tile NORTH / WEST / SOUTH / EAST

ARROWS: Same as WASD

0: Go to Surface

1: Go to Underground 1

2: Go to Underground 2

3: Go to Underground 3

4: Go to Underground 4

## FAQ

**Q: When I try to launch OutpostHD, I'm told that I'm missing "msvcp140.dll" and "vcruntime140.dll". How do I fix this?**

A: You are missing some dependencies that OutpostHD requires in order to run. You'll need to visit the Microsoft website in order to download and install the [Visual C++ Redistributable](https://docs.microsoft.com/en-US/cpp/windows/latest-supported-vc-redist?view=msvc-170) package.

**Q: How do I get started?**

Choose **Survey sites** for a recommendation or **Choose manually** to preview a location. Click or tap a tile to select it. You can select another tile before committing. The center must be at least four tiles from the map edge and the entire 3×3 footprint must be free of ore and impassable terrain.

Select **Land here**, then press **Enter** to deploy the SEED Lander.

**Q: Can I automatically skip the splash/logo screens?**

A: Yes. After the first time the game runs, an automatically generated configuration file is saved in your user directory ('config.xml'). Open this file in a text editor, look for the line that says 'skip-splash' and change 'value' from 'false' to 'true'.

**Q: The keybindings for movement (WASD) don't work well on my keyboard layout, can this be changed?**

A: Not yet; keybindings are hard coded. This will, however, change in the future to configurable keybindings.

**Q: The game generally works but there are some graphics problems like missing or corrupt textures. How can I fix this?**

A: This is a result of some budget GPU drivers attempting and failing to accommodate for texture resolutions that are not a power of two (e.g., 16x16, 32x32, 128x128, etc.). There really isn't a way to fix this as generally these issues show up on budget laptops and mobile devices with integrated Intel GPU's.

This is something that will improve over time -- the game is still under heavy development and a lot changes under the hood. While we've made considerable effort to align all visuals to power of two textures, it's likely we're going to miss some here and there. If you do find textures/images that are blurry or don't look right please point it out on the forums or the Discord server. It'll really help me out when I miss something!

**Q: Robots I'm building in the factory never become available. Why?**

A: In order to use the robots that your factory builds, you'll need both a Robot Command Center and a Warehouse with enough space to store the robot.

When robots are produced by a Factory, they are first moved to a Warehouse. On the next turn, they are assigned to a Robot Command Center. Without the Warehouse the Robot will sit, finished, on the Factory assembly line with nowhere to go.

After they're moved to a Warehouse, you'll need to have a Robot Command Center with available slots. When you first start the game, you're given 3 slots for robots (this is for the initial three robots though after you place your miner you can build another robot type to fill the now vacant slot). Each Robot Command Center can handle 10 robots.

**Q: There are mines that are distant from my colony that I can't place robots on. Why?**

A: Press **R** or click the antenna beside the minimap to check the deposit. Robots can reach tiles inside the cyan Command Center boundary and the gold areas beyond it. Build Communications Towers to extend their reach or launch a Commsat for planet-wide coverage.

**Q: I've built Comm. Towers far away from my colony but I can't place structures, only robots. Why?**

A: Most buildings need to be inside the cyan Command Center boundary. Towers and satellites extend robot coverage only. Press **R** and point at a tile to check its range.

**Q: I have a question that's not answered here. How can I get help?**

A: You can visit [The Outpost Universe Forums](http://forum.outpost2.net) and visit the Main Projects forum or join the [Outpost Universe Discord Server](https://discord.gg/kDz5Q3t).
