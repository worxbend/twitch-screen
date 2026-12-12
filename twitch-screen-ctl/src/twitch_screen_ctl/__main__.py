"""Module execution entrypoint: python3 -m twitch_screen_ctl."""
from .cli import main

if __name__ == "__main__":
    raise SystemExit(main())
