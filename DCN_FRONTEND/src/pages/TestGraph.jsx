import axios from "axios";
import React, { useState, useEffect } from "react";
import { LineChart } from "@mui/x-charts/LineChart";

const TestGraph = () => {
  const [data, setData] = useState([]);
  const [timeLabels, setTimeLabels] = useState([]);

  useEffect(() => {
    const fetchGraphData = async () => {
      try {
        const response = await axios.get("http://localhost:3000/testGraph");
        const newValue = response.data.value;

        setData((prevData) => [...prevData, newValue].slice(-50)); // Keep only the last 100 values
        setTimeLabels((prevLabels) => [...prevLabels, new Date().toLocaleTimeString()].slice(-50)); // Store time labels
      } catch (error) {
        console.error("Error fetching data:", error);
      }
    };

    fetchGraphData(); // Fetch initially

    const interval = setInterval(fetchGraphData, 1000); // Fetch every 5 seconds

    return () => clearInterval(interval); // Cleanup on unmount
  }, []);

  return (
    <div className="flex flex-col justify-center mx-auto mt-10">
      <h2>Live Test Graph</h2>
      <LineChart
        xAxis={[{ scaleType: "point", data: timeLabels }]}
        series={[{ data: data, label: "PV", color: "blue" }]}
        width={window.innerWidth - 40} // Dynamic full width
        height={600}
        grid={{vertical:true, horizontal: true }}
        skipAnimation={true}
        
      />
    </div>
  );
};

export default TestGraph;
