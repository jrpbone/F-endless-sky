# Endless Sky: B1 Enhanced

Endless Sky for Android tablets and phones, with standard game controls: a joystick on the left, action buttons on the right, and an action wheel you open by holding your ship.

This is a personal fork by [John Ralph P. Bone (@jrpbone)](https://github.com/jrpbone). It is unofficial, and is not affiliated with or endorsed by the projects it builds on.

**The Android port is the work of [thewierdnut](https://github.com/thewierdnut), in [endless-mobile](https://github.com/thewierdnut/endless-mobile).** This fork only changes the touch controls on top of it. The game itself is [Endless Sky](https://github.com/endless-sky/endless-sky), created by Michael Zahniser and its contributors.

![Steering with the joystick while firing](docs/screenshots/touch-controls.jpg)

## About the game

Endless Sky is a 2D space trading and combat game. Start with a small ship, then trade, carry passengers, take missions, hunt pirates or follow the main story. The [official website](https://endless-sky.github.io/) has the player's manual.

## What this fork changes

- **Joystick that follows your hand.** It stays hidden until you touch the lower left part of the screen, then appears under your thumb.
- **Steer and act at the same time.** Other fingers can press buttons without interrupting the joystick.
- **Organized buttons.** Star map, jump and land sit below the ship status, with large attack and missile buttons under your right thumb.
- **Next enemy and next friendly.** Each starts with the nearest ship, then cycles through the rest.
- **Ship wheel.** Hold your ship to talk, board, stop and more. Every action keeps its own place.
- **Easier wheels.** A short drag is enough to choose, and the fleet and menu wheels can also be tapped open.
- **Planet display.** The target circle shows the planet you are landing on, until you target a ship.
- **Your own formation.** Give each escort a place around your ship. Assigned escorts hold it, even in combat, and the whole formation moves at a speed the slowest ship can keep.
- **Protected wrecks.** A few seconds after a ship is disabled, most stray shots miss it, so you have time to board it.
- **Jettison while boarding.** Drop cargo from the boarding screen to make space for loot.
- **Monthly crew pay.** Salaries add up daily and are paid on the first day of the month.
- **Boarding battles.** Board a disabled ship and fight your way to its captain in first person, loud or in stealth. Then take its parts or capture it. The old boarding screen is a game rule away.
- **The fight goes on outside.** Every ship around you keeps fighting in slow motion while you board, with its real place, colors and guns. Watch it on the way over and through the windows. Stray shots hit the ship you are in, ships flee or jump away, and what happens there counts when you return to space. Your own ship can be lost too, and then the captured ship becomes your flagship. Both the speed and the loss are game rules.
- **Arrange your ship.** Look at a box, a table, a locker or a plant on your deck and carry it to another place. Big things need a second man, and somebody comes to help. Or press **Arrange inside** in the outfitter and drag everything from above. It stays there, and it is your cover when somebody boards you.
- **A place on no star map.** With the [Umbra Fortress](https://github.com/jrpbone/F-endless-mobile/tree/umbra-plugin) plugin, your fleet can fly through a rift to a star fortress of your own. Fly to its gate from your seat, dock in a hall that fits the biggest ships, walk out over the door of your own ship, and visit its outfitter, trading hall, shipyard, crew bar, job office and bank. Without the plugin, nothing changes.
- **Bring your own ships.** A plugin can come with the deck of its ship. Then you can walk through it, board it when others fly it, and defend it, like every ship of the game. The [Ship Builder](https://github.com/jrpbone/F-endless-mobile/tree/ship-builder), an app of its own, makes such plugins.
- **Defend your own ship.** When a pirate boards your disabled ship, you fight on your own deck. You start with a pistol, and the rifles hang in the hatch room, first come, first served. Hold the bridge and the reactor, and save your cargo. When you win, their ship leaves a minute later: climb their rope, or walk out through the hole in your wall, and take their ship. You can come back the same way. If you fall, you go on as one of your men. A game rule turns it off.
- **Fix your ship.** Hold Fix at the cabinet beside your reactor for ten seconds, and a disabled ship flies again with half of its hull.
- **Walk your ship.** Hold your ship and choose "Walk my ship", or click its picture in the corner on a PC. Look around while everything outside goes on slowly. Pirates who dock find you where you stand. The "Ship mode" button takes you back to the normal view.
- **Fly from the captain's seat.** The deck shows the real space of the game, whether you walk or sit, and everything moves slowly there. Move the mouse, or drag a finger, and the nose follows your crosshair. W and S drive the engines, A and D still turn, and on a tablet you can use the joystick or switch to arrow keys. Space and C (or two buttons) tip the nose up and down too, and Z goes back to height 0. The yellow mark shows where an enemy will be when your shots arrive: put the ring of your nose on it. Focus keeps your eyes on an enemy, but the aim is yours. V looks around. Click a system on the star map to set the route, as in the normal game, and jump, land, or board a disabled ship. The autopilot goes on if you leave your seat, and you are back on the deck after you depart. A man runs to each turret when you sit down, and shoots as you order.
- **Fight without leaving the deck.** If somebody boards you while you are on your deck, the ship does not reload: the alarm goes off, your crew runs for the weapons in uniform, spreads out over the rooms and helps where they break in. When you dock at a downed ship, the sergeant briefs everybody, and only then do the men change into their gear. Afterwards you are still on your deck, also when the boarding began in the normal view: sit down, and you fly the ship from there. Only **Ship mode** goes back to the view from above.
- **Bring your captain back.** If you fall, you go on as one of your men and look like him. When it is over, a mark leads to your body. Pick it up, and you are the captain again.
- **Main power.** The repair at the reactor brings the hull to 50%, and then the shields charge slowly until they are full. A hit stops that for a moment.
- **Coolant.** When the reactor runs hot, turn the red wheel beside it. The heat goes out for a minute, even if the ship is overheated. You can also send one of your men: talk to him, or press the Cool reactor button (U) while you fly.
- **Your bridge.** On big ships the floor is higher from the door to your seat and lower in front of you, with crew consoles along the walls. Cargo and turret seats stay out of the room where you plan the boardings.
- **Your second in command runs the ship with you.** He sees what is wrong, sends the nearest free people, checks that it gets done, and tells you. Hold the button with his face (`G` on a PC) for his orders: jump to a nearby system, everybody to the turrets, repair, cool the reactor, report, follow me. A tap gives you a short report. Look at him to choose whether he acts on his own or asks first. He never flies, except for a jump that you order.
- **Emergencies on board.** Fire, a hole in the hull, a coolant leak, wounded people, somebody who hides on your ship, a fight in the crew. Each has a cause, and you can take care of it yourself: hold the button in front of it. A game rule makes them rare, more frequent, or turns them off.
- **No power, no light.** When your ship is disabled, its lights and screens go out room by room, doors open slowly, and you and your crew use flashlights until the main power at the reactor is back.
- **Feel what weapons do.** Ions make the lights flicker, slowing puts ice on your windows, corrosion leaves green spots, and an open shield shows its holes. Scrambled guns jam, heat fills the bridge with orange light, and hits push the whole deck. Enemies show the same effects, with small pictures that say how strong they are. A new button turns on your cloaking device. Game rules change the speed and turn off the height or the effects.
- **Things to do on board.** Aim at one of your men and right click, or tap him on a tablet, to talk and give orders without any window. Hand out weapons for the next boarding, practice in the shooting range, throw out cargo crates, open the star map, and hail nearby ships from the bridge.
- **Brig.** Prisoners sit behind bars with a guard at the door, and one of them may change his mind and join you. Everybody keeps his species: a Hai who joins you stays a Hai, in your colors.
- **A crew with things to do.** Your men walk around, talk and check the weapon racks. When the sergeant starts a briefing they salute you, sit down on the chairs, and get up again when he is done.
- **Guards.** Up to a quarter of your hand weapons, at most 12, are out with guards. Pairs walk from room to room, and on bigger crews others stand at the doors of the biggest room. The rack shows how many weapons are free. Guards give theirs back when a boarding needs them, and they are armed already when somebody breaks in.
- **Elites.** A man who survived 3 battles and beat 5 enemies can become an elite: a breacher, medic, sharpshooter or hacker. Talk to the sergeant, or use the ship screen on small ships, and choose. There is no limit.
- **Sprint.** Hold Shift on a PC, or slide your thumb onto the lock above the joystick.
- **Weapons room.** All turret seats stand together in one room. Sit down and you are the turret: you look along your barrels. The white crosshair is as quick as your hand, and the barrels follow at the speed the weapon can really turn. The green frame shows where they point now, and that is where the shots go. The yellow mark shows where to aim. Every shot uses the weapon's real damage, energy and ammo. Your crew fires the rest, and every hit counts when you return to space.
- **Repair crew.** Hits leave smoking spots on the walls. If you have men on board, they slowly weld your hull while you walk around.
- **Change ships.** Make a captured ship your own, and choose which cargo comes along.
- **Short crews.** One spare man is enough to take a captured ship along, but a ship with too few people is hard to fly until you hire more.
- **Wounds heal.** Wounded men get 25% of their health back each day.
- **Join or leave.** Everybody who surrenders decides whether to join you. Whoever refuses rides along as a passenger and leaves at the next port.
- **Boarding crew.** Plan the attack on the screen in your hatch room and choose who comes along. Every hand weapon your flagship owns hangs on the rack, and everybody needs one.

## Controls

| Action | How |
| --- | --- |
| Steer and accelerate | Touch the lower left area and drag |
| Afterburner | Hold its button, below the target circle |
| Attack, missiles, star map, jump, land | Buttons on the right |
| Target the next enemy or friendly ship | Their buttons on the right |
| Target a ship or planet | Tap it |
| Clear the target | Double tap the target circle |
| Ship wheel | Hold your own ship, or drag away from it |
| Fleet orders | Hold or tap the fleet button (shown when you have escorts) |
| Menu wheel | Tap the double arrow in the corner |
| Cancel a wheel | Lift your finger where you started, or tap an empty spot |
| Zoom | Pinch |

### Custom buttons

On the main menu, tap **Edit Buttons**.

- Drag a button to move it. Buttons can't overlap each other.
- Tap a button, then use the sliders to change its size and opacity.
- **Save** keeps your layout, **Cancel** undoes your changes, and **Reset all** brings back the default layout (tap **Save** to keep it).

If you move a wheel button near an edge, its options turn to stay on the screen.

### Choosing ships in shops

- Tap a ship icon in the outfitter or shipyard to select only that ship.
- Hold an icon to start selecting several ships, then tap others to add or remove them. This ends when only one ship is left.
- Drag an icon to reorder your fleet.

### Formation

| Action | How |
| --- | --- |
| Select an escort | Tap it, or tap its icon in the lower left corner |
| Give it a place | Double tap where it should be |
| Deselect it | Tap empty space once |
| Remove it from the formation | Double tap it, or its icon |
| End the formation | Tap your own ship three times |

Your ship is the center, and the formation turns with it. Escorts without a place behave as usual. The formation breaks up for jumps and landings, then forms again. The afterburner lets you leave the formation's speed limit, so you can escape.

![Action wheel with a ship targeted](docs/screenshots/action-wheel.jpg)

The ship wheel has talk to ship, board, target asteroid, fast-forward, stop, message log, player info and talk to planet. Actions you can't use right now are dimmed.

If the joystick is missing, turn on **Onscreen Joystick** in Preferences.

### Disabled ships

A ship that has been disabled for 2.5 seconds becomes protected. After that:

- Each shot that reaches it has a 33.33% chance to do damage, no matter who fired it. The rest fly past.
- A ship you are targeting always takes your full damage. If it is friendly, you lose reputation as usual.
- Hitting a disabled ship by accident never costs you reputation.
- You and your escorts cannot damage your own ships. Your disabled ships have their own hit chance.
- Ships that a mission wants you to destroy are not protected.

### Jettisoning cargo while boarding

Tap **Jettison** on the boarding screen, choose an item, then enter how much to drop. Tapping **Take** without enough space offers the same list. Mission cargo is not listed.

### Crew pay

Each crew member earns 1,000 credits per month, collected on the first day of the month. The bank shows what they have earned so far, and you get a reminder three days before. Crew who die before payday are not paid.

You can change all of these numbers, or turn the features off, on the third page of **Gamerules**. That button is on the main menu, but it is hidden for pilots whose gamerules are locked, which is the default.

## Install

You need Android 5.0 or newer on an ARM device.

1. Sign in to GitHub and open the [Actions tab](https://github.com/jrpbone/F-endless-mobile/actions).
2. Open the latest **CI** run that has an **Artifacts** section at the bottom.
3. Download `endless-mobile-debug-latest.apk` and unzip it to get `app-debug.apk`.
4. Open `app-debug.apk` on your device and allow the install. If an older version is there, Android updates it and keeps your pilots. If not, it installs the game.

**On a Windows PC:** download `EndlessSky-BoardingBattles-Setup` from the same page, unzip it, and run the installer. The same file is also the update: if the game is there already, it brings it to the new version in the same folder and keeps your pilots. The game has its own saved games in `%APPDATA%\endless-sky-battles`, so it does not touch the original Endless Sky. The boarding battles need Microsoft Edge WebView2, which is part of Windows 10 and 11. Press **K** in a battle to see the keys.

> **Back up your saves first.** This fork uses the same app ID as the original port but a different signing key. You must uninstall the F-Droid version before installing this one, and uninstalling can delete your saves. After that, new builds of this fork install as updates.

For the original port, use [F-Droid](https://f-droid.org/packages/com.github.thewierdnut.endless_mobile/).

## Status

This fork includes the original game's changes up to December 22, 2026 (version 0.11.5-alpha). That is a development version, so back up your saves before updating.

The new controls were tested with simulated touches in a desktop build. Testing on real Android devices is still in progress, so expect some rough edges. Report control problems in [this fork](https://github.com/jrpbone/F-endless-mobile), not to the original projects.

## Versions

The first three numbers are the version of the original game, and the last one counts the releases of this fork. `0.11.5.66` is release 66, made from Endless Sky 0.11.5-alpha.

- [`VERSIONS.md`](VERSIONS.md) says what is new in each release.
- The branch [`original`](../../tree/original) is the original game that this fork starts from, without any change.
- The branch [`releases`](../../tree/releases) starts there and has one commit for each release. [Compare them](../../compare/original...releases) to see everything this fork changes.
- `VERSION` holds the number. Both apps read it.

## Build

- **On GitHub:** go to Actions, choose **CI**, then **Run workflow** on the `android` branch.
- **Android, on your computer:** see the [Android build instructions](android/build_instructions.md).
- **Desktop:** see the [developer readme](docs/readme-developer.md).

Development happens on the `android` branch.

## Credits

- **Android port:** [thewierdnut](https://github.com/thewierdnut), author of [endless-mobile](https://github.com/thewierdnut/endless-mobile)
- **Original game:** Michael Zahniser and the [Endless Sky](https://github.com/endless-sky/endless-sky) contributors, listed in [credits.txt](credits.txt)
- **Voices of the Umbra Fortress:** made with Kokoro (Apache 2.0) and Piper with the [LibriTTS-R](https://www.openslr.org/141/) voices (CC BY 4.0)
- **Touch controls in this fork:** [John Ralph P. Bone](https://github.com/jrpbone)

## License

The code is licensed under the [GNU GPL, version 3](license.txt) or later. Artwork, sounds and other assets have their own licenses, listed in the [copyright](copyright) file.
