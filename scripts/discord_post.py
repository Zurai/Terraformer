#!/usr/bin/env python3
"""The post about a release in the Discord.

  discord_post.py v0.25.0                  shows the post and checks its length
  discord_post.py v0.25.0 --check-webhook  also asks Discord whether the webhook exists
  discord_post.py v0.25.0 --post           posts it

The text is announcements/<tag>.md, see announcements/README.md. Without that file it is
a short one. The address of the webhook comes from the environment, DISCORD_WEBHOOK: whoever
knows it can post, so it is never printed.
"""

import argparse
import json
import os
import pathlib
import re
import sys
import urllib.error
import urllib.request

ROOT = pathlib.Path(__file__).resolve().parent.parent
RELEASES = "https://github.com/Zurai/Terraformer/releases/tag/"
LIMIT = 2000    # characters in one Discord message


def message(tag):
    path = ROOT / "announcements" / f"{tag}.md"
    if path.exists():
        text = path.read_text(encoding="utf-8").strip()
        if not text:
            sys.exit(f"announcements/{tag}.md is empty")
    else:
        print(f"no announcements/{tag}.md, so the short text", file=sys.stderr)
        text = f"**Terraformer {tag} is out!**"
    if RELEASES + tag not in text:
        text += f"\n\nDownload and changelog: {RELEASES}{tag}"
    length = len(text.encode("utf-16-le")) // 2
    if length > LIMIT:
        sys.exit(f"the post has {length} characters, Discord takes {LIMIT}")
    return text, length


def webhook():
    url = os.environ.get("DISCORD_WEBHOOK", "").strip()
    if not url:
        sys.exit("DISCORD_WEBHOOK is not set")
    if not re.fullmatch(r"https://(?:(?:ptb|canary)\.)?discord(?:app)?\.com/api/(?:v\d+/)?webhooks/\d+/[\w-]+", url):
        sys.exit("DISCORD_WEBHOOK is not the address of a Discord webhook")
    return url


def call(url, body=None):
    # Discord turns away Python's own User-Agent.
    headers = {"User-Agent": "Terraformer-Release (release post, 1.0)", "Content-Type": "application/json"}
    data = None if body is None else json.dumps(body).encode("utf-8")
    try:
        with urllib.request.urlopen(urllib.request.Request(url, data, headers), timeout=30) as answer:
            return json.load(answer)
    except urllib.error.HTTPError as error:
        sys.exit(f"Discord says {error.code} {error.reason}")
    except urllib.error.URLError as error:
        sys.exit(f"Discord cannot be reached: {error.reason}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("tag")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--check-webhook", action="store_true")
    mode.add_argument("--post", action="store_true")
    args = parser.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")
    if not re.fullmatch(r"v\d+\.\d+\.\d+", args.tag):
        sys.exit("the tag looks like v0.25.0")

    text, length = message(args.tag)
    print(f"{text}\n\n({length} of {LIMIT} characters)", flush=True)
    if args.check_webhook:
        call(webhook())
        print("the webhook exists, nothing was posted")
    elif args.post:
        # No pings, whatever the text says. wait=true: the answer is the message, or an error.
        call(webhook() + "?wait=true", {"content": text, "allowed_mentions": {"parse": []}})
        print("posted")


if __name__ == "__main__":
    main()
