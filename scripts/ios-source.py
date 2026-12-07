#!/usr/bin/env python3
"""Writes the release's AltStore source (docs/PACKAGING.md, "Updating on iOS"): the list AltStore and SideStore read
to install the .ipa and to offer each new release as an update. iOS lets no app install another, so this is how an
iPhone updates. The release job uploads it with the packages; players add its stable URL once:
https://github.com/<repo>/releases/latest/download/altstore-source.json

    scripts/ios-source.py TAG IPA [OUT]     (OUT defaults to dist/altstore-source.json)
"""
import datetime
import json
import os
import re
import sys

REPOSITORY = "Voicedrew11/verdite1"
BUNDLE_ID = "io.github.voicedrew11.verdite1"   # cmake/ios.cmake's KF_IOS_BUNDLE_ID
MIN_IOS = "17.0"                                # ios/Info.plist.in's MinimumOSVersion
SOURCE_NAME = "altstore-source.json"


def main() -> int:
    if len(sys.argv) not in (3, 4):
        print(__doc__, file=sys.stderr)
        return 2
    tag, ipa = sys.argv[1], sys.argv[2]
    out = sys.argv[3] if len(sys.argv) == 4 else os.path.join("dist", SOURCE_NAME)
    if not re.fullmatch(r"v\d+\.\d+\.\d+", tag):
        print(f"{tag} is not a release's tag (vMAJOR.MINOR.PATCH)", file=sys.stderr)
        return 1
    version = tag[1:]   # the app's CFBundleShortVersionString, which AltStore checks the .ipa against
    download = f"https://github.com/{REPOSITORY}/releases/download/{tag}/{os.path.basename(ipa)}"
    source = {
        "name": "Verdite1",
        "identifier": f"{BUNDLE_ID}.source",
        "sourceURL": f"https://github.com/{REPOSITORY}/releases/latest/download/{SOURCE_NAME}",
        "website": f"https://github.com/{REPOSITORY}",
        "apps": [{
            "name": "Verdite1",
            "bundleIdentifier": BUNDLE_ID,
            "developerName": REPOSITORY.split("/")[0],
            "subtitle": "King's Field, native.",
            "localizedDescription": "A native port of King's Field (Japan, SLPS-00017). It ships no game data: "
                                    "it asks for your own disc image on first launch.",
            "iconURL": f"https://raw.githubusercontent.com/{REPOSITORY}/{tag}/ios/Assets.xcassets/AppIcon.appiconset/AppIcon.png",
            "versions": [{
                "version": version,
                "date": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
                "downloadURL": download,
                "size": os.path.getsize(ipa),
                "minOSVersion": MIN_IOS,
                "localizedDescription": f"Verdite1 {version}: https://github.com/{REPOSITORY}/releases/tag/{tag}",
            }],
            "appPermissions": {"entitlements": [], "privacy": {}},
        }],
        "news": [],
    }
    with open(out, "w", encoding="utf-8") as f:
        json.dump(source, f, indent=2)
        f.write("\n")
    print(out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
