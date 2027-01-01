# Versions and releases

## The number

`app/version.txt` holds Homeport's version, and no other file does. `app/build.sh` stamps it into the app (`app/stamp_version.sh`), the
settings and the form for reports read it from there, and the website asks GitHub which release is the newest.

It is `major.minor.patch`:

| Part | Goes up when |
| --- | --- |
| patch, 0.1.**2** | there is a new release: new games, new Windows calls, repairs |
| minor, 0.**2**.0 | people have to do something: games made before must be made again, a newer macOS is needed, or a recipe is written another way |
| major, **1**.0.0 | Homeport is no preview any more |

- A number is used once. A release that turns out bad gets a new number, never new files under the old one.
- After a release, the first change raises `app/version.txt`. So a build between two releases bears the number of the coming one, and its
  settings say "development build" and the commit.
- The tag is `v` and the number: `v0.1.2`. The two first ones were `v0.1.0-preview.1` and `v0.1.1-preview.2`. All before 1.0 are marked
  as previews on GitHub.
- Which games should be made again is told apart from this: each app holds a checksum of the parts it was made with (`HomeportParts`).

## A release

In the public repository, with the full tests passed on this code (`ctest`, plain and with the memory checks):

1. In `CHANGELOG.md`, "Unreleased" becomes `## <version>, <date>`. `docs/releases/<version>.md` says in plain words what is new, how to
   open it the first time, and what was not tried.
2. Commit, push to `main`, and `app/release.sh check`. It names everything that is not ready.
3. `app/release.sh build`. It builds the app, runs its tests, and lays the zip, its checksum and the source of the GPL and LGPL programs
   into `build/release/<version>/`. Open that app once and look.
4. `app/release.sh publish` puts exactly those files on GitHub, as a draft first, and compares the checksum that GitHub gives of each. The
   release is public when all are there. When the connection breaks for good, start it again: it goes on with what is missing.
5. `site/publish.sh`. The website then names this release.
6. Raise `app/version.txt`.
