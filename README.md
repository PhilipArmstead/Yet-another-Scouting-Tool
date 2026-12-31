Yet another Scouting Tool
===

# About

This app reads player data from your running Football Manager 24 game and lets you search the player database. It also
rates players by how well they play specific roles.

It has only been tested with
the [Steam version of Football Manager 24](https://store.steampowered.com/app/2252570/Football_Manager_2024/), v24.4.2.

It runs on Windows 10 (version 1703 or later) and Windows 11, and is a single file: put **YaST.exe** wherever you like
and run it. There's nothing to install.

To keep your options from an earlier version, copy its options.yaml (it's in the same folder as the old YaST.exe) to the
folder the new YaST.exe is in before you run it for the first time. Do that before uninstalling the old version, which
deletes the file.

## Features

### Search for players

- Search based on a number of factors:
	- age
	- position
	- nationality
	- current/potential ability
	- rating
	- club
	- interest in joining your club
- Click "My club" to list every player at the club you manage. It replaces any filters you had set, and only shows
  while a save is loaded and you have a club

![Screenshot of player search](docs/player-search.png?v=2)

- See each player's chance of fulfilling his potential (the "PA chance" column)
	- Many players are held below their PA by a hidden cap. "75% (145 PA)" means his cap is 145, and he has a 75% chance
	  of getting within 5% of it. No brackets means no cap, and "(?)" means the game hasn't rolled his cap yet
	- "46%" means that of 100 players like him, about 46 would get within 5% of their PA (or cap) before they stop growing.
	  The rest usually improve too, but stall short of it
	- It goes up with: less CA still to gain, more growing years left (growth ends at about 30, or 32 for goalkeepers, and
	  later for some late bloomers), being under 20, better training facilities at his club, and higher Professionalism
	- Small clubs hold players back. The game stops growth at a level set by the reputation of his club and its league,
	  lower still for part-time, amateur and non-contract players. A low chance can mean he needs a bigger club
	- Playing regularly matters from the age of 18, and fully from 21
	- It describes his situation today: it assumes he stays at his club (or loan club), keeps playing as much as he does
	  now, has average coaching and avoids serious injuries. It changes if he moves or his playing time does
	- The formula was fitted to 416 careers simulated with FM24's own development code. When tested on players left out
	  of the fit, those given under 20% made it 5% of the time, and those given over 80% made it 90% of the time. Treat
	  anything in between as a rough guide

- See who to send up for corners (the "Corner target" column)
	- It's what a player adds to the team's goal difference per match as the main target at your corners. Jumping Reach
	  above 10 matters most, and Heading mostly helps players who can also jump
	- It was measured on centre-backs. A later test found the same bonus for full-backs, defensive midfielders, inside
	  forwards and strikers, at about two thirds of the size shown, so trust the order more than the exact numbers
	- You can add it to a player's rating, but a Full-Back's may already count a small part of it
	- It's for one main target: three of them won't add up to three times as much

- Sort players by how good they are at taking penalties (the "Penalties" column)
	- It's a weighted average of two attributes, out of 20: (Penalty Taking x 100 + Pressure x 57) / 157. No other
	  attribute clearly mattered in tests in FM24's match engine
	- It works for penalties during a match and for shootouts

- See how keen each player is to join the club you manage, on a transfer or on loan (the "Interest" column)
	- Choose "Transfer" or "Loan" in the filters, and the least interest to show. The column follows the same choice
	- **It's an estimate.** It follows FM24's own calculation, but covers only the main reasons a player would or wouldn't
	  join. In one save it was compared with the game's own search, offering the playing time that search assumes: it gave
	  the same level for about 94% of players
	- It assumes you offer the playing time he has now, so the game's search, which often assumes more, can show him as
	  keener. Offering him a bigger role helps, and a smaller one hurts
	- "Won't talk" means he'd refuse to discuss it. Wages, his agent and your scouts' knowledge aren't counted
	- It's blank for your own players, for loans of players without a club, and if you have no club

### Follow your favourites

- Click the star next to a player in the search results to make him a favourite, or select him and press Space
	- This is separate from your shortlists in the game, which it doesn't change
- The app saves a snapshot of each favourite when you add him, and then once a month in the game: his attributes, how
  well he knows each position, CA and value. There's no way to view them in the app yet
	- It can only do that while it's running with your save loaded. If you miss a few months, you get one snapshot for
	  them
	- Each career has its own favourites. Saves of the same career share them, and if you go back to an older save, new
	  snapshots replace the ones after that date
	- If you remove a player, his snapshots are deleted once six months have passed in the game. Add him again before then
	  to keep them

### Analyse players

- See all the attributes for any player (including hidden and personality) as well as a rating for each role they can
  play. The attributes that matter most in their best role are highlighted; click another role to highlight its
  attributes instead
- See how effective each striker is as an Advanced Forward (or a Pressing Forward on a support duty, who needs the same
  attributes), each defensive midfielder as a Defensive Midfielder on a
  support duty, each goalkeeper as a Sweeper Keeper on a defend duty, each centre-back as a Ball Playing Defender on a
  defend duty, each full-back as a Full-Back on an attack duty, each attacking midfielder (AMC) as an Attacking
  Midfielder on an attack duty, and each winger (AML/AMR) as an Inside Forward on an attack duty
	- The centre-back score is for one who stays back at corners. For the one you send up, add his "Corner target"
	- Each score is the expected change in the team's goal difference per match, against a player with 10 in every
	  attribute. Its weights were measured in FM24's match engine
	- The "Rating" column in search results is the player's best score. It is blank for players who can't play any of these roles
	- The Inside Forward and Attacking Midfielder scores use FM27's weights instead, because they predicted real players
	  in FM24's match engine better than the measured ones did. Only the Inside Forward's Jumping Reach above 10 is
	  measured: it is worth about twice FM27's weight

![Screenshot of player info](docs/player-info.png?v=2)

### Analyse a squad

- Assemble the best XI from all players in search results, for a given formation, based on player role ratings. Click the "x" by
  a player to see who would take their place
- View squad depth, outlining the strength of your options in each position
- Wing-backs and wide and central midfielders have no role yet, so the best XI leaves those slots empty and squad
  depth leaves those positions out

![Screenshot of best XI](docs/best-xi.png?v=2)
![Screenshot of squad depth](docs/squad-depth.png?v=2)

## Options

The app can be customised by modifying the **options.yaml** file in `%LOCALAPPDATA%\YaST`, which is created on the first
run. The options file is subject to a "hot-reload" meaning changes will be reflected immediately without having to
restart the app.

See the [options guide](docs/OPTIONS.md) for more information.

# Feature request?

[Open an issue](https://github.com/PhilipArmstead/Yet-another-Scouting-Tool/issues), clearly labelled as a feature
request, and I'll consider adding it to the app.

# Troubleshooting

For troubleshooting information, see
the [troubleshooting guide](docs/TROUBLESHOOTING.md). If you struggle with an issue you can't
resolve, [open an issue](https://github.com/PhilipArmstead/Yet-another-Scouting-Tool/issues).

# Development

For build requirements, source-build instructions, and developer troubleshooting, see
the [development guide](docs/DEVELOPMENT.md).

# Credits

For attribution of all art assets in this project, see the [credits page](docs/CREDITS.md).

No generative AI was used in the production of any art in this project.

# Support

If you enjoy using this tool and think it's worth a cup of tea, consider kicking me a couple of quid. Any contributions
are **extremely** appreciated.

[![Support me on Ko-fi](docs/kofi.png?v=1)](https://ko-fi.com/philarmstead)