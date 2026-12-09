# Privacy

ReSettlered IV collects no data about you or your games. It goes online
only in the cases below, and only to GitHub. The game's own network code
gets no connection, since the runtime gives it no network functions.

| When | To | What happens |
|---|---|---|
| Every start of the launcher, unless **Settings**, **Updates** is off | `api.github.com` | asks for the newest release of the chosen channel (releases or nightly); only installed packages do this, not a program built from the source |
| You press **Update** | `github.com` (release downloads) | downloads the new package |
| You press a button that opens a web page (another ReSettlered project, a release's page) | your browser | opens the page |

Each request carries the program's name, `ReSettlered4`, as its user
agent. GitHub sees your IP address, as with any website; its own privacy
statement applies there.

## Discord

When the Discord desktop app is running, the game sends your activity to
it over a local connection. The activity identifies ReSettlered IV and
its process. It shows the main menu or the kind of game, the map's
filename without the folder or extension when available, and the time
since you started or loaded the map. Discord can show this on your profile.
**Discord status** is on by default. Turn it off in the launcher's
**Settings**, or under **ReSettlered IV**, **Settings** in the game's
main menu. Turning it off in the game clears the activity right away.

## Your files

Saved games, settings and logs stay in the data folder on your computer
([where](README.md#where-your-saves-logs-and-settings-are)). Nothing
uploads them. A bug report carries only what you attach to it yourself.
