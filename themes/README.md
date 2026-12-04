# Opal theme store

Themes listed in `index.json` show up in Opal under **Theme store → Online**.

## Share yours

1. In Opal, open **Opal Preferences → Colors → Share theme** and save the `.opaltheme` file.
2. Add it to this folder with a short lowercase file name, for example `my-theme.opaltheme`.
3. Add an entry to `index.json`:

```json
{ "name": "My Theme", "author": "your name", "description": "One line about it.", "file": "my-theme.opaltheme" }
```

4. Open a pull request.

Files must sit directly in this folder, end in `.opaltheme`, and stay under 64 KB.
