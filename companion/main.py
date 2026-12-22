"""Windows console entry point."""
if __name__ == "__main__":
    import multiprocessing
    multiprocessing.freeze_support()
    import sys
    from pathlib import Path
    if not getattr(sys,"frozen",False):
        sys.path.insert(0, str(Path(__file__).resolve().parent / "src"))
    if sys.argv[1:] == ["--self-test"]:
        import asyncio
        from pst.smoke import exercise
        asyncio.run(exercise())
    elif len(sys.argv)==1:
        from pst.ui import Terminal
        try:
            terminal = Terminal()
        except Exception:
            raise SystemExit("Cannot start PST. Check your private profile and local disk space.")
        terminal.run()
    else:
        raise SystemExit("Usage: PST.exe [--self-test]")
