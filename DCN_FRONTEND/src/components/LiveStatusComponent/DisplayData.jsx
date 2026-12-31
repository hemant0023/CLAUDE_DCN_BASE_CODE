import React from "react";
import { useLiveStatusContext } from "../../context/LiveStatusContext";

const DisplayData = ({data}) => {
  // const { data, loading, error } = useLiveStatusContext();

  // if (loading) {
  //   return <div className="h-16 text-center text-gray-400">Loading...</div>;
  // }
  // if (error) {
  //   return <div className="h-16 text-center text-white">{error}</div>;
  // }
    return (
        <>          
          <div className='flex flex-row justify-end mb-2 h-10 items-start justify-center'>
            <span className='text-red-400 text-6xl w-64 ml-6 text-center'>{data?.PARAMETER_VALUE || "0.0"}</span>
            <span className='text-white font-bold mt-2 mr-5'>PV</span>
          </div>
        </>
      );
};

export default DisplayData;