import React from 'react'
import { useLiveStatusContext } from '../../context/LiveStatusContext';

const MiddlePanelUnit = ({data}) => {
  // const { data, loading, error } = useLiveStatusContext();

  // if (loading) {
  //   return <div className="h-10 text-center text-gray-400">Loading...</div>;
  // }
  // if (error) {
  //   return <div className="h-10 text-center text-white">{error}</div>;
  // }
  
  
  const renderUnit = () => {
    if (data.INDICATOR_UNIT === 0) {
      return <span className="text-amber-400">°C</span>;
    } else if (data.INDICATOR_UNIT === 1) {
      return <span className="text-amber-400">°F</span>;
    } else if(data.INDICATOR_UNIT === 2) {
      return <span className=" text-amber-400">%</span>;
    }
    else{
      return <span className=" text-amber-400"></span>;
    }
  };
  return (
    <>
        <div className='flex font-bold justify-end mr-7 '>     
 
          <span className='text-amber-400'>{renderUnit()}</span>
        </div>
     
    </>
  )
}

export default MiddlePanelUnit;