import React,{useState} from 'react'
import SetSV from '../SetSV';
import Button from '../Button';
import SoftAlarm from '../settingsComponent/SoftAlarm';

const Nippon = ({slave}) => {

  const [showSetSV, setShowSetSV] = useState(false);
  const [showSoftAlarm, setShowSoftAlarm] = useState(false);
    const [currentSlide, setCurrentSlide] = useState(1);


    const slides = [slave?.SLIDE_1, slave?.SLIDE_2, slave?.SLIDE_3];

    const nextSlide = () => {
      setCurrentSlide((prev) => (prev < slides.length ? prev + 1 : 1));
    };
  
    const prevSlide = () => {
      setCurrentSlide((prev) => (prev > 1 ? prev - 1 : slides.length));
    };

  const getStyle = (indicator) => 
    indicator ? 'text-amber-400 font-bold' : 'text-white font-bold'; // Example style logic

  return (
    <>
      {/* <div
        className={`absolute inset-0 rounded-lg ${
          slave?.SOFT_ALARM_ALERT === "ALERT_NORMAL"
          ? "animate-pulse shadow-[0_0_40px_rgba(0,255,0,0.8)]"
          : slave?.SOFT_ALARM_ALERT === "ALERT_LOW"
          ? "animate-pulse shadow-[0_0_40px_rgba(255,255,0,0.8)]"
          : slave?.SOFT_ALARM_ALERT === "ALERT_HIGH"
          ? "animate-pulse shadow-[0_0_40px_rgba(255,1,1,1)]"
          : ""
        }`}
        ></div>
      

      <div className='flex justify-between items-center text-white font-bold text-sm'>
          <span className='text-amber-500'>NIPPON</span>
        <span className='text-white'>{slave?.SLAVE_MODEL}</span>
      </div>
      <div className='p-2 flex flex-col gap-2 items-center my-2'>
        <span className='text-3xl font-bold text-white '>{slave?.DEVICE_NAME}</span>
        <span className='text-md font-bold text-white w-full text-center h-1 '>{slave?.DEVICE_BATCH_ID}</span>
      </div>


      <div className='flex flex-row justify-end mb-2 h-10 items-start justify-center'>
        <span className='text-red-400 text-6xl w-64 ml-6 text-center'>{slave?.PARAMETER_VALUE || "0.0"}</span>
        <span className='text-white font-bold mt-2 mr-5'>PV</span>
      </div>


      <div className='flex font-bold justify-end mr-7 '>     
        <span className="text-amber-400">
          {slave?.INDICATOR_UNIT === 0
            ? "°C"
            : slave.INDICATOR_UNIT === 1
            ? "°F"
            : slave.INDICATOR_UNIT === 2
            ? "%"
            : ""}
        </span>
      </div>


      <div className=''>
        <div className="grid grid-cols-2 items-center gap-1 ml-2 mt-2 mb-2 h-10 text-white">
          <div className="text-red-400 font-bold text-4xl text-center col-span-1 ">
            {slave?.SET_VALUE || "00"}
          </div>
         
          <Button onClick={()=> setShowSetSV(true)} label="SV" className="w-20 text-xs font-bold"/>
            
        </div>
      </div>


      <div className="flex flex-row justify-between mt-2 mx-4 text-white font-bold">
          <span className={`${getStyle(slave?.INDICATOR_OUT_1)} ml-6`}>OUT1</span>
          <span className={getStyle(slave?.INDICATOR_OUT_2)}>OUT2</span>
          <span className="">MAIN</span>
        </div>

        <div className="flex flex-row justify-center gap-4 font-bold mt-2 ml-10 text-white">
          <span className={""}>AL1</span>
          <span className={`${getStyle(slave?.INDICATOR_AL1)} mr-4`}>AL2</span>

        </div>


    <div className="flex justify-center items-center h-8 mt-2 ml-10">


          <Button label="ALARM" onClick={()=>setShowSetSV(true)} className="w-28 text-xs font-bold mr-6"/>
        
    </div> */}

        <div className="container text-white m-4 h-85 w-72 bg-black rounded px-8 py-4 relative">
        <div
          className={`absolute inset-0 rounded-lg pointer-events-none ${
          slave?.SLIDE_1?.PARAMETER_1?.SOFT_ALARM_ALERT === "ALERT_NORMAL"
          ? "animate-pulse shadow-[0_0_40px_rgba(0,255,0,0.8)]"
          : slave?.SLIDE_1?.PARAMETER_1?.SOFT_ALARM_ALERT === "ALERT_LOW"
          ? "animate-pulse shadow-[0_0_40px_rgba(255,255,0,0.8)]"
          : slave?.SLIDE_1?.PARAMETER_1?.SOFT_ALARM_ALERT === "ALERT_HIGH"
          ? "animate-pulse shadow-[0_0_40px_rgba(255,1,1,1)]"
          : ""
        }`}
        ></div>
          <div className="header flex justify-between text-amber-500 font-bold">
            <span>NIPPON</span>
            <span>{slave?.SLAVE_MODEL}</span>
          </div>
    
          <div className="content p-2 flex flex-col items-center">
            <h2 className="text-3xl font-bold">{slave?.DEVICE_NAME}</h2>
            <p className="text-md font-bold h-5">{slave?.DEVICE_BATCH_ID}</p>
          </div>
          
          {slides[currentSlide - 1]?.SLIDE_HEADER === "DEFAULT" ? (
       
            <div className="MAIN CONTAINER flex flex-col justify-center pr-2 py-2 rounded h-60">
    
                   <div className="flex flex-row justify-end mb-2 h-10 items-start justify-center">
                     <span className="text-red-400 text-6xl w-64 ml-6 text-center">
                       {slave?.SLIDE_1?.PARAMETER_1?.PARAMETER_VALUE || "0.0"}
                     </span>
                     <span className="text-white font-bold mt-2 mr-5">PV</span>
                   </div>
            
                   <div className="flex font-bold justify-end mr-7 ">
                     <span className="text-amber-400">
                       {slave?.SLIDE_1?.PARAMETER_1?.INDICATOR_UNIT === 0
                        ? "°C"
                        : slave?.SLIDE_1?.PARAMETER_1?.INDICATOR_UNIT === 1
                        ? "°F"
                        : slave?.SLIDE_1?.PARAMETER_1?.INDICATOR_UNIT === 2
                        ? "%"
                        : ""}
                    </span>
                  </div>
            
                  <div className="">
                    <div className="grid grid-cols-2 items-center gap-1 ml-2 mt-2 mb-2 h-10 text-white">
                      <div className="text-red-400 font-bold text-4xl text-center col-span-1 ">
                        {slave?.SLIDE_1?.SET_VALUE || "00"}
                      </div>
                      <Button onClick={()=> setShowSetSV(true)} label="SV" className="w-20 text-xs font-bold"/>
                    </div>
                  </div>
            
                  <div className="flex flex-row justify-between mt-2 mx-4 text-white font-bold">
                    <span className={`${getStyle(slave?.SLIDE_1?.PARAMETER_1?.INDICATOR_OUT_1)} ml-6`}>OUT1</span>
                    <span className={getStyle(slave?.SLIDE_1?.PARAMETER_1?.INDICATOR_OUT_2)}>OUT2</span>
                    <span className="">MAIN</span>
                  </div>
            
                  <div className="flex flex-row justify-center gap-4 font-bold mt-2 ml-10 text-white">
                    <span className={""}>AL1</span>
                    <span className={`${getStyle(slave?.SLIDE_1?.PARAMETER_1?.INDICATOR_AL1)} mr-4`}>AL2</span>
                  </div>
            
                  <div className="flex justify-center items-center h-8 mt-2 gap-4 ">
        
            
                    <Button label="ALARM" onClick={()=>setShowSoftAlarm(true)} className="w-20 text-xs font-bold"/>
                  </div>
                  </div>
          ) : (
            <div className="slide-content p-4 rounded h-60 font-bold">
              <h3 className="text-center text-xl">{slides[currentSlide - 1]?.SLIDE_HEADER}</h3>
              {Object.entries(slides[currentSlide - 1] || {}).map(([key, param], index) => (
                key !== "SLIDE_HEADER" && (
                  <div key={index} className="flex justify-between my-2">
                    <span className="text-white">{param.NAME || key}</span>
                   <div>
                   <span className="text-red-400 font-bold">{param.VALUE || param.PARAMETER_VALUE || "--"}</span>
                   <span className="text-amber-400">{param.UNIT || ""}</span>
                   </div>
                  </div>
                )
              ))}
            </div>
          )}
    
          <div className="flex justify-between my-2">
            <Button label="<" onClick={prevSlide} variant="secondary" />
            <Button label=">" onClick={nextSlide} variant="secondary" />
          </div>
        </div>
    {showSetSV && (
          <div className="z-10 fixed inset-0 flex items-center justify-center bg-black bg-opacity-50">
            <div className="relative bg-white rounded shadow-lg p-4 w-96 border-4 border-orange-500 rounded-xl">
              <SetSV
              // decimalPointInteger={10}
              //   selectedSlaveId={slave?.SLAVE_ID}
              //   selectedSlaveNo={slave?.SLAVE_NO}
              //   deviceName={slave?.DEVICE_NAME}
              //   slaveMake={slave?.SLAVE_MAKE}
              //   slaveModel={slave?.SLAVE_MODEL}
              decimalPointInteger={10}
              selectedSlaveId={slave?.SLAVE_ID}
              selectedSlaveNo={slave?.SLAVE_NO}
              deviceName={slave?.DEVICE_NAME}
              slaveMake={slave?.SLAVE_MAKE}
              slaveModel={slave?.SLAVE_MODEL}
              setShowSetSV={setShowSetSV}
              DCN_Name= {slave?.DCN_NAME}
              />
              <Button
                variant="secondary"
                className="absolute top-0 right-2 mt-1 text-xs bg-red-500 text-white rounded-xl"
                onClick={() =>setShowSetSV(false)}
                label="CLOSE"
              />
            </div>
          </div>
        )}
         {showSoftAlarm && (
          <div className="z-10 fixed inset-0 flex items-center justify-center bg-black bg-opacity-50">
            <div className="relative bg-white p-6 rounded-lg shadow-lg max-w-6xl">
              <div className="flex justify-between my-2">
              <div className="font-bold text-lg text-orange-500">{slave?.DEVICE_NAME}</div>
                <Button
                  onClick={()=>setShowSoftAlarm(false)}
                  className="text-xs"
                  label="CLOSE"
                  variant="secondary"
                />
              </div>
              <SoftAlarm
                setShowSoftAlarm={setShowSoftAlarm}
                softAlarmThreshold={slave?.SOFT_ALARM_THRESHOLD}
                alarmSlaveId={slave?.SLAVE_ID}
                alarmSlaveNo={slave?.SLAVE_NO}
                slaveMake={slave?.SLAVE_MAKE}
                slaveModel = {slave?.SLAVE_MODEL}
              />
            </div>
          </div>
        )}

    </>
  )
}

export default Nippon
