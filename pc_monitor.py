import psutil
import GPUtil
import socket
import time
import requests
import asyncio
from datetime import datetime
import wmi
import pythoncom
from config import ESP_IP, UDP_PORT, UPDATE_INTERVAL, OPENWEATHER_API_KEY, CITY

# Try to import Windows Media SDK (winrt or winsdk)
HAS_MEDIA = False
try:
    from winrt.windows.media.control import GlobalSystemMediaTransportControlsSessionManager as SessionManager
    HAS_MEDIA = "winrt"
except ImportError:
    try:
        from winsdk.windows.media.control import GlobalSystemMediaTransportControlsSessionManager as SessionManager
        HAS_MEDIA = "winsdk"
    except ImportError:
        print("Warning: 'winrt' or 'winsdk' not found. Media info will be disabled.")

# --- WEATHER CACHE ---
weather_cache = {"temp": "--", "last_update": 0}

def get_cpu_temp():
    # Attempt 1: WMI (Admin often required)
    try:
        pythoncom.CoInitialize()
        w = wmi.WMI(namespace="root\\wmi")
        temp = w.MSAcpi_ThermalZoneTemperature()
        if temp: 
            t = (temp[0].CurrentTemperature / 10.0) - 273.15
            if t > 0: return int(t)
    except: pass
    
    # Attempt 2: psutil sensors (Linux/some Windows)
    try:
        temps = psutil.sensors_temperatures()
        if 'coretemp' in temps:
            return int(temps['coretemp'][0].current)
    except: pass
    
    return 0

def get_weather():
    global weather_cache
    now = time.time()
    if now - weather_cache["last_update"] < 600:
        return weather_cache["temp"]
    
    try:
        url = f"http://api.openweathermap.org/data/2.5/weather?q={CITY}&appid={OPENWEATHER_API_KEY}&units=metric"
        res = requests.get(url, timeout=3).json()
        if "main" in res:
            temp = int(res["main"]["temp"])
            weather_cache = {"temp": str(temp), "last_update": now}
            return weather_cache["temp"]
    except: pass
    return weather_cache["temp"]

async def get_media_info():
    if not HAS_MEDIA: return "No Media"
    try:
        sessions = await SessionManager.request_async()
        current_session = sessions.get_current_session()
        if current_session:
            info = await current_session.try_get_media_properties_async()
            title = info.title if info.title else "Unknown"
            # Limit title to avoid packet bloat
            return title[:30]
    except Exception as e:
        pass
    return "No Media"

def get_metrics():
    cpu = int(psutil.cpu_percent())
    ctemp = get_cpu_temp()
    ram = psutil.virtual_memory()
    ram_p = int(ram.percent)
    ram_u = round(ram.used / (1024**3), 1)
    ram_t = int(ram.total / (1024**3))
    
    gpu_u, gpu_t = 0, 0
    try:
        gpus = GPUtil.getGPUs()
        if gpus:
            gpu_u = int(gpus[0].load * 100)
            gpu_t = int(gpus[0].temperature)
    except: pass

    now = datetime.now()
    t_str = now.strftime("%H:%M")
    d_str = now.strftime("%d/%m/%Y")
    
    # Weather with abbreviation (First 2-3 chars + Temp)
    city_tag = CITY.split(",")[0].strip()
    if len(city_tag) > 3:
        # Simple abbreviation: "Sao Paulo" -> "SP" (standard) or first 2 chars
        if city_tag.lower() == "sao paulo": city_tag = "SP"
        elif city_tag.lower() == "rio de janeiro": city_tag = "RJ"
        elif city_tag.lower() == "belo horizonte": city_tag = "BH"
        else: city_tag = city_tag[:2].upper()
    
    wx = f"{city_tag} - {get_weather()}"
    
    return f"CPU:{cpu},CTEMP:{ctemp},GPU:{gpu_u},GTEMP:{gpu_t},RAM:{ram_p},RAM_U:{ram_u},RAM_T:{ram_t},WX:{wx}"

async def main():
    print("="*40)
    print("   ADVANCED PC MONITOR (UDP + mDNS)")
    print("="*40)
    print(f"Target: {ESP_IP} (or espmonitor.local)")
    print(f"Media Tracking: {'ENABLED' if HAS_MEDIA else 'DISABLED'}")
    
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    
    try:
        while True:
            base_metrics = get_metrics()
            song = await get_media_info()
            
            full_data = f"{base_metrics},SONG:{song}\n"
            
            try:
                sock.sendto(full_data.encode('utf-8'), (ESP_IP, UDP_PORT))
            except Exception as e:
                print(f"UDP Error: {e}")
                
            await asyncio.sleep(UPDATE_INTERVAL)
            
    except KeyboardInterrupt:
        print("\nStopping...")
    finally:
        sock.close()

if __name__ == "__main__":
    asyncio.run(main())
