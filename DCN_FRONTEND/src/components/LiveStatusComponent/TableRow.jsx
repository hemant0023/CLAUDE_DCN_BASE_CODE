import React from "react";

const TableRow = ({ channel, parameters }) => {
  return (
    <tr>
      <td className="p-2 border- border-gray-200 text-center">{channel}</td>
      <td className="p-2 border border-gray-200 text-center">
        <select className="w-full rounded border-gray-300 text-center">
          {parameters.map((param, index) => (
            <option key={index}>{param}</option>
          ))}
        </select>
      </td>
      <td className="p-2 border border-gray-200 text-center">0</td>
      <td className="p-2 border border-gray-200 text-center">0</td>
      <td className="p-2 border border-gray-200 text-center">
        <input
          type="checkbox"
          className="form-checkbox h-5 w-5 text-blue-600"
        />
      </td>
    </tr>
  );
};

export default TableRow;
