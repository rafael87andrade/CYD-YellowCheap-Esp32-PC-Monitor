import asyncio
import sys
from pc_monitor import get_media_info, HAS_MEDIA

async def test():
    print("="*40)
    print("      MEDIA TRACKING TEST")
    print("="*40)
    
    if not HAS_MEDIA:
        print("[-] ERROR: 'winsdk' is not installed or available.")
        print("Please run: pip install winsdk")
        return

    print("[*] Tracking current media... (Play something on Spotify or YouTube)")
    
    # Try multiple times to catch a song
    for i in range(5):
        song = await get_media_info()
        print(f"[{i+1}] Current Media: {song}")
        await asyncio.sleep(2)

if __name__ == "__main__":
    try:
        asyncio.run(test())
    except KeyboardInterrupt:
        print("\nTest stopped.")
