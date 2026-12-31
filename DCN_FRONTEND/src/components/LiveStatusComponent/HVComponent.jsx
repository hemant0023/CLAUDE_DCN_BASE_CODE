import React, { useState } from "react";
import { useLiveStatusContext } from '../../context/LiveStatusContext';

const HVComponent = ({data}) => {
  // const { data, loading, error } = useLiveStatusContext();

  // if (loading) {
  //   return <div className="h-10 text-center text-gray-400">Loading...</div>;
  // }
  // if (error) {
  //   return <div className="h-10 text-center text-white">{error}</div>;
  // }
    return (
        <div className="justify-center border border-orange-400 my-2">
        <div className='flex flex-row justify-between items-center mt-2 mt-3'>
          <span className='text-sm font-bold text-white w-full ml-8 h-6 '>HEATING MV</span>
          <span className="text-red-400 font-bold text-md mr-6 w-[120px]">{data?.HEATING_SIDE_MV || "0.0"}</span>
        </div>
        <div className='flex flex-row justify-between items-center mt-2 mb-5'>
        <span className='text-sm font-bold text-white w-full ml-8 h-6'>COOLING MV</span>
        <span className="text-red-400 font-bold text-md mr-6 w-[120px]">{data?.COOLING_SIDE_MV || "0.0"}</span>
      </div>
      </div>
      )
}

export default HVComponent;
