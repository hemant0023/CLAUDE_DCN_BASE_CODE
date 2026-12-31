
// import PropTypes from "prop-types";
// import React from "react";
// import "../index.css";

// const Button = ({
//   label,
//   onClick,
//   active = false, 
//   type = "button",
//   disabled = false,
//   className = "",
//   variant = "primary", // Default is 'primary'
// }) => {
//   const buttonClasses = active
//     ? "bg-brown-500 text-white" // Active state styles
//     : variant === "primary"
//     ? "bg-gradient-to-b from-[#FFA500] to-[#FF8C00] hover:from-[#FF8C00] hover:to-[#FF8C00]" 
//     : "bg-gradient-to-b from-[#87CEFA] to-[#4682B4] hover:from-[#4682B4] hover:to-[#4169E1]" 
//     const disabledClasses = disabled ? "cursor-not-allowed opacity-50" : "";
//   return (
//     <button
//       type={type}
//       onClick={onClick}
//       disabled={disabled}
//       className={`text-white xl:text-xs 2xl:text-xs  font-bold border-1 rounded-[0.7rem] px-4 py-2 transition duration-200 drop-shadow-lg ${disabledClasses} ${buttonClasses} ${className}`}
//     >
//       {label}
//     </button>
//   );
// };

// Button.propTypes = {
//   label: PropTypes.string.isRequired,
//   onClick: PropTypes.func,
//   type: PropTypes.string,
//   disabled: PropTypes.bool,
//   className: PropTypes.string,
//   variant: PropTypes.oneOf(["primary", "secondary"]), 
// };

// export default Button;



import PropTypes from "prop-types";
import React from "react";
import "../index.css";

const Button = ({
  label,
  onClick,
  active = false,
  type = "button",
  disabled = false,
  className = "",
  variant = "primary", // Default is 'primary'
}) => {
  const buttonClasses = active
    ? "bg-brown-500 text-white" // Active state styles
    : variant === "primary"
    ? "bg-gradient-to-b from-[#FFA500] to-[#FF8C00] hover:from-[#FF8C00] hover:to-[#FF8C00]" // Orange
    : variant === "secondary"
    ? "bg-gradient-to-b from-[#87CEFA] to-[#4682B4] hover:from-[#4682B4] hover:to-[#4169E1]" // Blue
    : variant === "red"
    ? "bg-gradient-to-b from-[#FF4444] to-[#CC0000] hover:from-[#CC0000] hover:to-[#990000]" // Red
    : variant === "green"
    ? "bg-gradient-to-b from-[#00CC00] to-[#009900] hover:from-[#009900] hover:to-[#006600]" // Green
    : variant === "violet"
    ? "bg-gradient-to-b from-[#EE82EE] to-[#9932CC] hover:from-[#9932CC] hover:to-[#8A2BE2]" // Violet
    : variant === "gray"
    ? "bg-gradient-to-b from-[#808080] to-[#666666] hover:from-[#666666] hover:to-[#4D4D4D]" // Gray
    : "bg-gray-500";

  const disabledClasses = disabled ? "cursor-not-allowed opacity-50" : "";

  return (
    <button
      type={type}
      onClick={onClick}
      disabled={disabled}
      className={`text-white lg:text-xs xl:text-xs 2xl:text-xs font-bold border-1 rounded-[0.7rem] px-4 py-2 transition duration-200 drop-shadow-lg ${disabledClasses} ${buttonClasses} ${className}`}
    >
      {label}
    </button>
  );
};

Button.propTypes = {
  label: PropTypes.string.isRequired,
  onClick: PropTypes.func,
  type: PropTypes.string,
  disabled: PropTypes.bool,
  className: PropTypes.string,
  variant: PropTypes.oneOf(["primary", "secondary", "red", "green", "violet"]),
};

export default Button;