import axios from "axios";
import { BASE_URL } from "../config";
function getISTDateTime(mode = "formatted") {
  const now = new Date();

  switch (mode) {
    case "formatted": {
      const options = { timeZone: "Asia/Kolkata", day: "2-digit", month: "short", year: "numeric" };
      const date = now.toLocaleDateString("en-GB", options);

      const timeOptions = { timeZone: "Asia/Kolkata", hour: "numeric", minute: "2-digit", hour12: true };
      const time = now.toLocaleTimeString("en-US", timeOptions);

      return { date, time };
    }

    case "iso": {
      const istNow = new Date(now.getTime() + 5.5 * 60 * 60 * 1000);
      return istNow.toISOString().split(".")[0];
    }

    default:
      throw new Error("Invalid mode. Use 'formatted' or 'iso'.");
  }
}
const DateAndTime = async () => {

  console.log("function called---------");

  try {
    const now = new Date();

    const formattedDateTime = getISTDateTime("formatted");
    const isoDateTime = getISTDateTime("iso");

    console.log("formattedTime : ", formattedDateTime);
    console.log("isoDateTime : ", isoDateTime)

    const response = await axios.post(`${BASE_URL}/SYSTEM_DATE_TIME`, {
      SYSTEM_DATE_TIME: {
        CREATE_TIME: formattedDateTime.time,
        CREATE_DATE: formattedDateTime.date,
        DATE_TIME: isoDateTime,
      },
    });
    console.log("--response--", response);

  } catch (error) {

  }
};

export default DateAndTime