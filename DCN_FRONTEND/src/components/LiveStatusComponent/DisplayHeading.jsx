import React from 'react'
import { useLiveStatusContext } from '../../context/LiveStatusContext';

const DisplayHeading = ({data}) => {
  // const { data, loading, error } = useLiveStatusContext();



    return (
        <div className='p-2 flex flex-col gap-2 items-center my-2'>
          <span className='text-3xl font-bold text-white '>{data?.DEVICE_NAME}</span>
        <span className='text-md font-bold text-white w-full text-center h-1 '>{data?.DEVICE_BATCH_ID}</span>

        </div>
      )
}

export default DisplayHeading;