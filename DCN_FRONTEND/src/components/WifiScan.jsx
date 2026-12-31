import { useState, useEffect } from "react";
import PropTypes from "prop-types";
import { LoaderIcon } from "react-hot-toast";

const WifiScan = ({ onClose, onSelectSSID, setWifiSSID,setWifiPassword }) => {
  const [wifiNetworks, setWifiNetworks] = useState([]);
  const [loading, setLoading] = useState(false);

  const fetchWifiNetworks = async () => {
    setLoading(true);
    try {
      const response = await fetch("/GET_WIFI_AVAILABLE_NETWORK");
      if (!response.ok) throw new Error("Network response was not ok");

      const data = await response.json();
      const networks = (data.AVAILABLE_WIFI_NETWORKS || [])
        .filter(network => network.SSID.trim() !== "")
        .map(network => ({
          ssid: network.SSID,
          rssi: network.RSSI,
          channel: network.CHANNEL
        }));

      setWifiNetworks(networks);
    } catch (error) {
      console.error("Error fetching Wi-Fi networks:", error);
    }
    setLoading(false);
  };

  useEffect(() => {
    fetchWifiNetworks();
  }, []);

  return (
    <div className="fixed inset-0 flex items-center justify-center bg-black bg-opacity-40 z-50 ">
      <div className="bg-white p-6 rounded-lg shadow-lg w-1/4">
        <div className="flex justify-between items-center mb-4">
          <h2 className="text-lg font-bold text-gray-700">AVAILABLE NETWORKS</h2>
          <button className="text-red-500 font-bold text-xl" onClick={onClose}>✕</button>
        </div>

        <div className="max-h-60 overflow-y-auto border p-3 rounded-lg">
          {loading ? (
            <span className="text-gray-500 text-sm flex flex-row items-center justify-around"><span>Scanning networks... </span><LoaderIcon color="orange-500"/> </span>
          ) : wifiNetworks.length > 0 ? (
            wifiNetworks.map((network, index) => (
              <div 
                key={index} 
                className="p-2 border-b last:border-none flex justify-between gap-10 items-center cursor-pointer hover:bg-gray-200"
                onClick={()=> 
                {

                  setWifiSSID(network.ssid);
                  setWifiPassword("")
                  onClose();
                }
                }
              >
                <span className="font-medium text-gray-700 flex-wrap">{network.ssid}</span>
                <span className="text-sm text-gray-500">📶 {network.rssi} dBm</span>
              </div>
            ))
          ) : (
            <p className="text-gray-500 text-sm">No networks found</p>
          )}
        </div>
      </div>
    </div>
  );
};
WifiScan.propTypes = {
  onClose: PropTypes.func.isRequired, // Ensures onClose is a required function
  onSelectSSID: PropTypes.func.isRequired, // Ensures onSelectSSID is a required function
};


export default WifiScan;

