"""Windows console entry point."""
if __name__ == "__main__":
    import multiprocessing
    multiprocessing.freeze_support()
    import sys
    from pathlib import Path
    if not getattr(sys,"frozen",False):
        sys.path.insert(0, str(Path(__file__).resolve().parent / "src"))
    from pst.settings import MODE, PIN, RELEASE
    if sys.argv[1:] == ["--self-test"] and MODE!="practice":
        if MODE=="commissioned":
            from tempfile import TemporaryDirectory
            from pst.release import stage
            with TemporaryDirectory() as tmp:
                stage(RELEASE,Path(tmp)/"check",*PIN)
        import esptool, serial
        from esptool.targets.esp32s3 import ESP32S3ROM
        from serial.tools import list_ports
        from pst.ui import Terminal
        if MODE=="commissioned":
            import asyncio
            async def startup():
                with TemporaryDirectory() as tmp:
                    async with Terminal(Path(tmp)/"Check").run_test(size=(120,36)) as pilot:
                        await pilot.pause()
            asyncio.run(startup())
        print("PASS  Offline package checks only",MODE,esptool.__version__)
    elif MODE=="identify" and len(sys.argv)==1:
        from pst.identify import main
        from pst.policy import Blocked
        try:
            main(PIN)
        except Blocked as error:
            print("Stopped.",error)
        except Exception:
            print("Stopped. Check the USB-C connection and ROM mode.")
        input("Press Enter to close.")
    elif sys.argv[1:] == ["--self-test"] and MODE=="practice":
        import asyncio
        from pst.smoke import exercise
        asyncio.run(exercise())
    elif len(sys.argv)==1 and MODE in ("commissioned","practice"):
        from pst.ui import Terminal
        try:
            terminal = Terminal()
        except Exception:
            raise SystemExit("Cannot start PST. Check your private profile and local disk space.")
        terminal.run()
    else:
        raise SystemExit("Usage: PST.exe [--self-test]")
