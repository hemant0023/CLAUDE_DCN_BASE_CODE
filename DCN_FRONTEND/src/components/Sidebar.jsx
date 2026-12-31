// import React from 'react'

// const Sidebar = () => {
    
//         return (
//           <div className='w-64 h-screen shadow-2xl  py-3'>
//             <div className='flex justify-center items-center pt-3'>
//               <h1 className='font-bold text-orange-500 text-xl stroke-gray-950 place-content-center'>FILTERS: </h1></div>
//               <div className='flex flex-col gap-3 font-bold text-xl text-orange-500'>
//                   <h3>Duration:</h3>
//               </div>
//            </div>
//          );
     
// };
// export default Sidebar;
import React from "react";

const Sidebar = () => {
  return (
    <div className="w-80 h-screen bg-white shadow-lg p-4 overflow-y-auto">
      <h2 className="text-orange-600 text-2xl font-bold mb-6 text-center">FILTERS:</h2>

      {/* Duration Section */}
      <div className="mb-6 shadow-md p-4 border-r-4">
        <h3 className="text-lg font-semibold text-orange-600">► DURATION:</h3>
        <div className="mt-2 space-y-2 text-sm">
          <label className="flex items-center">
            <input type="radio" name="duration" className="mr-2" />
            LAST 30 MINS
          </label>
          <label className="flex items-center">
            <input type="radio" name="duration" className="mr-2" />
            LAST 6 HOURS
          </label>
          <label className="flex items-center">
            <input type="radio" name="duration" className="mr-2" />
            LAST 12 HOURS
          </label>
          <label className="flex items-center">
            <input type="radio" name="duration" className="mr-2" />
            LAST 24 HOURS
          </label>
          <label className="flex items-center">
            <input type="radio" name="duration" className="mr-2" />
            CUSTOM RANGE
          </label>
          <div className="flex space-x-2 mt-2">
            <input
              type="date"
              className="w-1/2 border border-gray-300 rounded p-1"
            />
            <input
              type="date"
              className="w-1/2 border border-gray-300 rounded p-1"
            />
          </div>
        </div>
      </div>

      {/* Device Name Section */}
      <div className="mb-6 shadow-md p-4 border-r-4">
        <h3 className="text-lg font-semibold text-orange-600">► DEVICE NAME:</h3>
        <select className="w-full border border-gray-300 rounded p-2 text-sm">
          <option value="">SELECT</option>
          <option value="device1">Blanket 1</option>
          <option value="device2">Blanket 2</option>
        </select>
      </div>

      {/* PV Section */}
      <div className="mb-6 shadow-md p-4 border-r-4">
        <h3 className="text-lg font-semibold text-orange-600">► PV:</h3>
        <div className="mt-2 space-y-2 text-sm">
          <label className="flex items-center">
            <input type="radio" name="pv" className="mr-2" />
            &lt;=
            <input
              type="number"
              className="ml-2 w-20 border border-gray-300 rounded p-1"
            />
          </label>
          <label className="flex items-center">
            <input type="radio" name="pv" className="mr-2" />
            <input
              type="number"
              className="w-16 border border-gray-300 rounded p-1"
            />
              =&gt; PV &lt;=
            <input
              type="number"
              className="ml-2 w-16 border border-gray-300 rounded p-1"
            />
          </label>
          <label className="flex items-center">
            <input type="radio" name="pv" className="mr-2" />
            GREATER THAN
            <input
              type="number"
              className="ml-2 w-20 border border-gray-300 rounded p-1"
            />
          </label>
        </div>
      </div>

      {/* SV Section */}
      <div className="mb-6 shadow-md p-4 border-r-4">
        <h3 className="text-lg font-semibold text-orange-600">► SV:</h3>
        <div className="mt-2 space-y-2 text-sm">
          <label className="flex items-center">
            <input type="radio" name="sv" className="mr-2" />
            LESS THAN
            <input
              type="number"
              className="ml-2 w-20 border border-gray-300 rounded p-1"
            />
          </label>
          <label className="flex items-center">
            <input type="radio" name="sv" className="mr-2" />
            <input
              type="number"
              className="w-16 border border-gray-300 rounded p-1"
            />
            =&gt; SV &lt;=
            <input
              type="number"
              className="ml-2 w-16 border border-gray-300 rounded p-1"
            />
          </label>
          <label className="flex items-center">
            <input type="radio" name="sv" className="mr-2" />
            GREATER THAN
            <input
              type="number"
              className="ml-2 w-20 border border-gray-300 rounded p-1"
            />
          </label>
        </div>
      </div>

      {/* Output Control Section */}
      <div className="mb-6 shadow-md p-4 border-r-4">
        <h3 className="text-lg font-semibold text-orange-600">► OUTPUT CONTROL:</h3>
        <div className="mt-2 space-y-2 text-sm">
          <label className="flex items-center">
            <input type="radio" name="output-control" className="mr-2" />
            ON
          </label>
          <label className="flex items-center">
            <input type="radio" name="output-control" className="mr-2" />
            OFF
          </label>
        </div>
      </div>

      {/* Hardware AL1 Section */}
      <div className="mb-6 shadow-md p-4 border-r-4">
        <h3 className="text-lg font-semibold text-orange-600">► HARDWARE AL1:</h3>
        <div className="mt-2 space-y-2 text-sm">
          <label className="flex items-center">
            <input type="radio" name="hardware-al1" className="mr-2" />
            ON
          </label>
          <label className="flex items-center">
            <input type="radio" name="hardware-al1" className="mr-2" />
            OFF
          </label>
        </div>
      </div>

      {/* Software Alarm Section */}
      <div className="mb-6 shadow-md p-4 border-r-4">
        <h3 className="text-lg font-semibold text-orange-600">► SOFTWARE ALARM:</h3>
        <div className="mt-2 space-y-2 text-sm">
          <label className="flex items-center">
            <input type="checkbox" name="software-alarm" className="mr-2" />
            DISABLE
          </label>
          <label className="flex items-center">
            <input type="checkbox" name="software-alarm" className="mr-2" />
            HIGH
          </label>
          <label className="flex items-center">
            <input type="checkbox" name="software-alarm" className="mr-2" />
            LOW
          </label>
          <label className="flex items-center">
            <input type="checkbox" name="software-alarm" className="mr-2" />
            NORMAL
          </label>
        </div>
      </div>

      {/* Apply and Clear Buttons */}
      <div className="mt-6 flex flex-col items-center">
        <button className="w-full bg-blue-500 text-white font-bold py-2 rounded mb-4 hover:bg-blue-600">
          APPLY
        </button>
        <button className="w-full bg-gray-200 text-red-600 font-bold py-2 rounded hover:bg-gray-300">
          CLEAR FILTERS
        </button>
      </div>
    </div>
  );
};

export default Sidebar;
