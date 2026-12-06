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

Paths are full or start with `~/`. Under `~/`, these folders follow their XDG variable when it is
set:

| Path | Variable |
|---|---|
| `~/.config/` | `$XDG_CONFIG_HOME` |
| `~/.local/share/` | `$XDG_DATA_HOME` |
| `~/.local/state/` | `$XDG_STATE_HOME` |
| `~/.cache/` | `$XDG_CACHE_HOME` |

A missing file has no forms, so a `from` that names one is a missing value and the program uses
its own default.

## libforms

    libforms/build.sh       # build/libforms.a, build/forms.lib on Windows
    libforms/tests/run.sh   # tests

```c
forms_file *file = forms_read("~/.config/desktop/bar.conf");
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

`forms_read` expands a `~/` path the same way `from` does, and takes a relative one from the working
folder. A `from` path that is neither full nor `~/` is taken from the folder of the file it sits in,
so a folder of forms files can move. `forms_source` lists every file a read touched, by full path and with the `from`
files, so a program can watch them all. `src/forms.odin` binds the same calls for Odin, without the `forms_` prefix.

## formjecter

    formjecter/build.sh     # build/formjecter
    formjecter/tests/run.sh # tests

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

## License

GPLv3, in `LICENSE`.
