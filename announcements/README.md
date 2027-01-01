# Posts in the Discord

One file per release, `<tag>.md` (`v0.25.0.md`). When the release is published on GitHub,
`.github/workflows/discord-release.yml` posts it as it is: the file has to be in the commit
the tag is on. Without a file the post only says that the version is out.

- In English, for players: what is new and worth a look, not the whole changelog
- Discord's Markdown: `**bold**`, `- lists`, `# headings`. A line break in the file is one in the post
- At most 2000 characters. The link to the release is added if the text has none
- Mentions such as `@everyone` do not ping anybody

`python scripts/discord_post.py v0.25.0` shows the post and checks its length.
