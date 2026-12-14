"""Fetch one device snapshot and filter locally without repeated HTTP requests."""

import os
from cudypy import CudyAPIError, CudyRouter, CudyUnsupportedError
import logging

# Configure the root logger globally
logging.basicConfig(level=logging.INFO, format='%(asctime)s - %(name)s - %(levelname)s - %(message)s')

import urllib3

# Suppress only the InsecureRequestWarning from urllib3
urllib3.disable_warnings(urllib3.exceptions.InsecureRequestWarning)

def main():
    try:
        with CudyRouter(
            "https://192.168.10.1",
            password="10767832"
        ) as router:
            devices = router.get_devices()
            for device in devices:
                if device.connection_type == "wifi":
                    print(device, device.signal_strength, device.formatted_bandwidth_down)
            print("Recently active (heuristic):", sum(d.recently_active is True for d in devices))
            print("Activity unknown:", sum(d.recently_active is None for d in devices))
            status = router.get_system_status()
            print("Firmware:", status.firmware, "uptime seconds:", status.uptime_seconds)
            wan = router.get_interface_status()
            print("WAN reported up:", wan.is_up, "protocol:", wan.protocol)
            if4G = router.get_interface_status("4G")
            print("4G reported up:", if4G.is_up, "protocol:", if4G.protocol)
            features = router.get_supported_features()
            print("Features:", features.raw)
            for port in router.get_ethernet_ports():
                print("Port:", port.label, "link:", port.link_up, "Mbps:", port.speed_mbps)
            for mode in router.get_work_modes():
                print("Available mode:", mode.mode, "name:", mode.name)
            print("Wi-Fi schedules:", len(router.get_wifi_schedule()))
            online_interfaces = router.get_online_interfaces()
            print("Online interfaces:", [i for i in online_interfaces])

            try:
                cellular_status = router.get_cellular_status("4G")
                print("Cellular status:", cellular_status.raw)
            except CudyUnsupportedError:
                print("This firmware does not expose cellular status")
    except (KeyError, ValueError, CudyAPIError) as error:
        print(error)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
