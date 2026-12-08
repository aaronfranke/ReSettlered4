# Privacy

ReSettlered IV has no accounts, no telemetry and no analytics. It sends
nothing about you or your games to the project. It goes online only in
the cases below, and only to GitHub. The game's own online and network
code has no connection: the runtime provides no network functions to it.

| When | To | What happens |
|---|---|---|
| Every start of the launcher, unless **Settings**, **Updates** is off | `api.github.com` | asks for the newest release of the chosen channel (releases or nightly); only installed packages do this, not a program built from the source |
| You press **Update** | `github.com` (release downloads) | downloads the new package |
| You press a button that opens a web page (another ReSettlered project, a release's page) | your browser | opens the page |

Each request carries the program's name, `ReSettlered4`, as its user
agent. GitHub sees your IP address, as with any website; its own privacy
statement applies there.

## Your files

Saved games, settings and logs stay in the data folder on your computer
([where](README.md#where-your-saves-logs-and-settings-are)). Nothing
uploads them. A bug report carries only what you attach to it yourself.
