// import React from 'react'
// import { useLiveStatusContext } from '../../context/LiveStatusContext';

// const Parameter = () => {
//   const { data, loading, error } = useLiveStatusContext();
 

//   if (loading) {
//     return <div className="h-10 text-center text-gray-400">Loading...</div>;
//   }
//   if (error) {
//     return <div className="h-10 text-center text-white">{error}</div>;
//   }
//   const al1Style =
//     data.CHANNEL_ALERT === "DISABLE"
//       ? " text-amber-400 font-bold mr-4"
//       : " text-white font-bold mr-4";
//   return (
//     <div className='flex flex-row justify-between mt-2 mx-2'>
//       <span className=' text-amber-400 font-bold ml-6'>OUT1</span>
//         <span className=' text-white font-bold '>OUT2</span>
//         <span className={al1Style}>AL1</span>
//     </div>
//   )
// }

// export default Parameter;
import React from 'react';
import { useLiveStatusContext } from '../../context/LiveStatusContext';

const Parameter = ({data}) => {
  // const { data, loading, error } = useLiveStatusContext();

  // if (loading) {
  //   return <div className="h-10 text-center text-gray-400">Loading...</div>;
  // }
  // if (error) {
  //   return <div className="h-10 text-center text-white">{error}</div>;
  // }

  // Determine styles based on the indicator values
  const getStyle = (indicator) => 
    indicator === 1 ? 'text-amber-400 font-bold' : 'text-white font-bold';

  return (
    <div className="flex flex-row justify-between mt-2 mx-2">
      <span className={`${getStyle(data?.INDICATOR_OUT_1)} ml-6`}>OUT1</span>
      <span className={getStyle(data?.INDICATOR_OUT_2)}>OUT2</span>
      <span className={`${getStyle(data?.INDICATOR_AL1)} mr-4`}>AL1</span>
    </div>
  );
};

export default Parameter;
