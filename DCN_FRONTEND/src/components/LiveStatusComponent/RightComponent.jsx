import React from "react";



function RightComponent({ disabled, onClick, data }) {

    
  return (
    <div>
      <div className="grid grid-cols-2 items-center gap-1 ml-2 mt-2 mb-2 h-10 text-white">
        <div className="text-red-400 font-bold text-4xl text-center col-span-1 ">
          {data?.SET_VALUE || "00"}
        </div>
        <button
          className={`w-20 rounded font-bold transform transition duration-150 active:scale-95 ${
            disabled
              ? "bg-gray-500 cursor-not-allowed"
              : "bg-gray-700 active:bg-gray-600 hover:bg-gray-800"
          } focus:outline-none text-center col-span-1 mr-6`}
          onClick={onClick}
          disabled={disabled}
        >
          SV
        </button>
      </div>


    </div>
  );
}

export default RightComponent;
