# forms

A config format and two tools. Nothing is evaluated.

| Folder | What |
|---|---|
| `libforms/` | the reader: C, with an Odin binding |
| `formjecter/` | puts forms values into other programs' config files |

## A forms file

Each form is a kind, then `:key value` pairs. `;` starts a comment.

    ; ~/.config/desktop/look.conf
    (look :theme "dark" :size 14)
    (button :icon "󰔎" :run "bar-actions nightlight")

A value can come from another file. This takes `:theme` from the first form in `look.conf` that
has one:

    (colors :scheme (from "~/.config/desktop/look.conf" :theme))

A form on its own line can take in every form of one kind from another file:

    (from "~/.config/fig/actions.conf" :action)

Paths are full or start with `~/`. `~/.config/` is `$XDG_CONFIG_HOME` and `~/.local/share/` is
`$XDG_DATA_HOME`, when set. A missing file has no forms, so a `from` that names one is a missing
value and the program uses its own default.

## libforms

    libforms/build.sh    # build/libforms.a

```c
char path[4096];
forms_path("~/.config/desktop/bar.conf", path, sizeof path);  // forms_read takes a full path
forms_file *file = forms_read(path);
if (forms_problem(file))
    fprintf(stderr, "%s\n", forms_problem(file));  // "PATH:LINE: what"

const forms_value *all = forms_all(file);
for (uint32_t index = 0; index < all->length; index++) {
    const forms_value *form = &all->items[index];
    if (strcmp(forms_kind(form), "button") == 0)
        printf("%s\n", forms_field_text(file, form, "run"));
}

int64_t size = 12;
forms_integer(forms_find(file, "size"), 6, 72, &size);  // size stays 12 when it is not a number from 6 to 72

forms_close(file);
```

`forms_source` lists every file a read touched, the `from` files too, so a program can watch
them all. `src/forms.odin` binds the same calls for Odin, without the `forms_` prefix.

## formjecter

    formjecter/build.sh  # build/formjecter

It reads `~/.config/formjecter/formjecter.conf`, applies each `inject` form once and exits. On the
first run it writes that file from the built-in config, which explains every key. It exits with 1
when any form was not applied.

    (inject
      :file "~/.config/foot/foot.ini"
      :line "font=monospace:pixelsize=$"
      :value (from "~/.config/desktop/look.conf" :size)
      :times 2)

Each line in `foot.ini` that starts with `font=monospace:pixelsize=` gets the size times 2 where
the `$` is. Run it at login, before the programs it writes for.

The plan and the decisions behind it are in `ws.md`.
