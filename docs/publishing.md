# Publishing a game

A raylib-km game can be shared as a desktop program, built for each system
as in [Linux](platforms/linux.md), [macOS](platforms/macos.md) and
[Windows](platforms/windows.md), and as a web page, built as in
[Web](web.md). This page lists common places to publish each, and what to
prepare. The stores' terms change; check their own documentation before you
publish.

## What to include

Whatever the store:

- The game: the executable, or the web build's directory.
- The files it loads, such as an `assets` directory. A desktop program finds
  them by relative paths; see
  [Files the program loads](platforms/linux.md#files-the-program-loads).
- The license notices: the `-licenses` directory that `keika build` writes,
  and for a web build the notices listed in
  [Distributing](web.md#distributing). raylib and raylib-km use the zlib
  license, which does not require shipping them, but other code in the
  program may.

Try the package on a computer that has never built the game, without
Kinmokusei, Go or a C compiler installed.

## On the web

A web build is a directory of static files, so any static host can serve it.
Browsers play a page's sound only after the player clicks or taps it; see
[Differences from desktop builds](web.md#differences-from-desktop-builds).

### itch.io

[itch.io](https://itch.io/) hosts browser games for free. Upload a ZIP of
the web build's directory, with `index.html` at the top of the archive, and
mark the upload as playable in the browser. The page from [Web](web.md)
loads everything by relative paths, as itch.io requires.

itch.io's [HTML5 documentation](https://itch.io/docs/creators/html5) lists
its limits: at most 1,000 files and 500 MB after extraction, and 200 MB for
a single file. A raylib-km web build, with its license notices, has about 50
files and a few megabytes.

itch.io's "Click to play" option, on by default, shows a button before the
game starts, which also gives the click that sound needs. Choose "Embed in
page" and set the viewport to the size the game passes to
`initWindow`, such as 800 by 450, or choose "Click to launch in fullscreen"
for a game that adapts to the window's size with
`ConfigFlags.WindowResizable`.

### GitHub Pages and other static hosts

[Serving the page](web.md#serving-the-page) describes publishing the
directory as it is, for example with GitHub Pages, which this site's demos
use. Other static hosts work the same way.

### Web game portals

Portals for browser games also accept HTML5 games. Each has its own review
and technical requirements, and some ask games to use their JavaScript SDK,
for example for ads; a raylib-km game would call such an SDK from its page's
JavaScript, outside the game.

## On the desktop

### itch.io

itch.io also distributes downloadable games: upload a ZIP for each system,
such as the Windows executable with its files, and mark each upload with its
system. itch.io's command-line uploader, butler, can upload new versions
from a script.

### Steam

[Steam](https://store.steampowered.com/) sells desktop games on Windows,
macOS and Linux. Publishing needs a Steamworks partner account and, for each
game, the Steam Direct fee: 100 US dollars, which is not refunded but is
returned once the game has earned 1,000 dollars, and a 30-day wait between
paying it and releasing the game. See Steamworks'
[documentation of the fee](https://partner.steamgames.com/doc/gettingstarted/appfee).

Each system's build is uploaded separately. Steam can also run a Windows
build on Linux and on the Steam Deck through its Proton compatibility layer;
a native Linux build is an alternative.

The Steamworks SDK, for achievements, cloud saves and similar features, is a
C++ library that raylib-km does not bind. A game can be sold on Steam
without it.

### Before publishing a desktop build

- **macOS** opens programs downloaded from the internet only if they are
  signed and notarized by Apple; see [macOS](platforms/macos.md#sharing-the-program).
- **Windows** shows a console window next to a program started from
  Explorer; see [Windows](platforms/windows.md#build-and-run).
- **Linux** players need the OpenGL and X11 libraries, which desktop systems
  include; see [Linux](platforms/linux.md#sharing-the-program).
