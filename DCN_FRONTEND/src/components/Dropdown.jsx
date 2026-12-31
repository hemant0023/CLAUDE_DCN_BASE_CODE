// import React, { useState, useEffect, useRef } from "react";

// const Dropdown = ({ options, placeholder = "Select an option", onSelect, className }) => {
//   const [isOpen, setIsOpen] = useState(false);
//   const [selectedOption, setSelectedOption] = useState("");
//   const dropdownRef = useRef(null); 

//   const handleOptionClick = (option) => {
//     setSelectedOption(option);
//     setIsOpen(false);
//     onSelect && onSelect(option);
//   };

//   // Close dropdown on outside click
//   useEffect(() => {
//     const handleClickOutside = (event) => {
//       if (dropdownRef.current && !dropdownRef.current.contains(event.target)) {
//         setIsOpen(false);
//       }
//     };
//     document.addEventListener("mousedown", handleClickOutside);
//     return () => document.removeEventListener("mousedown", handleClickOutside);
//   }, []);

//   return (
//     <div className="relative w-64" ref={dropdownRef}>
//       <button
//         onClick={() => setIsOpen(!isOpen)}
//         className={`flex mt-4 w-[42vw] text-sm block px-7 py-3 border border-gray-300 rounded-lg focus:outline-none focus:ring-2 focus:ring-orange-300 focus:border-orange-500 ${className} ${
//           selectedOption ? "text-gray-600" : "text-gray-400"
//         }`} // Change the text color when selectedOption is set
//       >
//         {selectedOption || placeholder}

//         {/* Orange Arrow Icon */}
//         <svg
//           xmlns="http://www.w3.org/2000/svg"
//           className="w-5 h-5 ml-auto text-orange-500"
//           fill="none"
//           viewBox="0 0 24 24"
//           stroke="currentColor"
//           strokeWidth={2}
//         >
//           <path
//             strokeLinecap="round"
//             strokeLinejoin="round"
//             d="M19 9l-7 7-7-7"
//           />
//         </svg>
//       </button>

//       {isOpen && (
//         <ul className="absolute z-30 mt-1 w-full bg-white border border-gray-300 rounded-lg shadow-lg max-h-48 overflow-auto">
//           {options.map((option, index) => (
//             <li
//               key={index}
//               className="text-gray-500 px-4 py-2 hover:bg-gray-100 cursor-pointer text-sm"
//               onClick={() => handleOptionClick(option)}
//             >
//               {option}
//             </li>
//           ))}
//         </ul>
//       )}
//     </div>
//   );
// };

// export default Dropdown;


import React, { useState, useEffect, useRef } from "react";

const Dropdown = ({
  options,
  placeholder = "Select an option",
  onSelect,
  className,
  defaultSelected="" , // New prop for default selection
}) => {

  const [isOpen, setIsOpen] = useState(false);
  const [selectedOption, setSelectedOption] = useState(defaultSelected); // Initialize with defaultSelected
  const dropdownRef = useRef(null);


  const handleOptionClick = (option) => {
    setSelectedOption(option);
    setIsOpen(false);
    onSelect && onSelect(option); // Trigger callback
  };

  // Close dropdown on outside click
  useEffect(() => {
    const handleClickOutside = (event) => {
      if (dropdownRef.current && !dropdownRef.current.contains(event.target)) {
        setIsOpen(false);
      }
    };
    document.addEventListener("mousedown", handleClickOutside);
    return () => document.removeEventListener("mousedown", handleClickOutside);
  }, []);

  return (
    <div className="relative w-64" ref={dropdownRef}>
      <button
        onClick={() => setIsOpen(!isOpen)}

        className={`flex mt-4 w-[44vw] xl:text-[10px] 2xl:text-sm block px-7 py-3 border border-gray-300 rounded-lg focus:outline-none focus:ring-2 focus:ring-orange-300 focus:border-orange-500 ${className} ${
         defaultSelected ? "text-gray-600" : "text-gray-400"
        }`} // Change the text color when selectedOption is set
      >
        {defaultSelected || placeholder}

        {/* Orange Arrow Icon */}
        <svg
          xmlns="http://www.w3.org/2000/svg"
          className="w-5 h-5 ml-auto text-orange-500"
          fill="none"
          viewBox="0 0 24 24"
          stroke="currentColor"
          strokeWidth={2}
        >
          <path
            strokeLinecap="round"
            strokeLinejoin="round"
            d="M19 9l-7 7-7-7"
          />
        </svg>
      </button>

      {isOpen && (
        <ul className="absolute z-30 mt-1 w-full bg-white border border-gray-300 rounded-lg shadow-lg max-h-48 overflow-auto">
          {options.map((option, index) => (
            <li
              key={index}
              className="text-gray-500 px-4 py-2 hover:bg-gray-100 cursor-pointer xl:text-[10px] 2xl:text-sm"
              onClick={() => handleOptionClick(option)}
            >
              {option}
            </li>
          ))}
        </ul>
      )}
    </div>
  );
};

export default Dropdown;
