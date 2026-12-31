// /** @type {import('tailwindcss').Config} */
// export default {
//   content: [
//     "./index.html",
//     "./src/**/*.{js,ts,jsx,tsx}",
//   ],

//   theme: {
//     extend: {
//       boxShadow: {
//          'custom-green': '0 0 20px 10px rgba(34, 197, 94, 0.8)', 
//         'custom-yellow': '0 0 20px 10px rgba(234, 179, 8, 0.8)', 
//         'custom-red': '0 0 20px 10px rgba(239, 68, 68, 0.8)',   
//       },
//     },
//   },
//   plugins: [],
// }

/** @type {import('tailwindcss').Config} */
export default {
  content: [
    "./index.html",
    "./src/**/*.{js,ts,jsx,tsx}",
  ],
  // theme: {
  //   extend: {
  //     boxShadow: {
  //       'custom-green': '0 0 20px 10px rgba(34, 197, 94, 0.8)', // green-500
  //       'custom-yellow': '0 0 20px 10px rgba(234, 179, 8, 0.8)', // yellow-500
  //       'custom-red': '0 0 20px 10px rgba(239, 68, 68, 0.8)',    // red-500
  //     },
  //     keyframes: {
  //       blink: {
  //         '0%, 100%': { boxShadow: 'none' }, // No shadow
  //         '50%': { boxShadow: 'inherit' },   // Show shadow
  //       },
  //     },
  //     animation: {
  //       blink: 'blink 2s infinite', // 2 seconds blinking loop
  //     },
  //   },
  // },

  theme: {
    extend: {
      colors: {
        brown: {
          500: "#8B4513",
        },
        industrial: {
          50: '#F9FAFB',
          100: '#F3F4F6',
          200: '#E5E7EB',
          300: '#D1D5DB',
          400: '#9CA3AF',
          500: '#6B7280',
          600: '#4B5563',
          700: '#374151',
          800: '#1F2937',
          900: '#111827',
        },
      },
      boxShadow: {
        'industrial-sm': '0 1px 2px 0 rgba(0, 0, 0, 0.05)',
        'industrial-md': '0 4px 6px -1px rgba(0, 0, 0, 0.1), 0 2px 4px -1px rgba(0, 0, 0, 0.06)',
        'industrial-lg': '0 10px 15px -3px rgba(0, 0, 0, 0.1), 0 4px 6px -2px rgba(0, 0, 0, 0.05)',
        'custom-green': '0 0 20px 10px rgba(34, 197, 94, 0.8)',
        'custom-yellow': '0 0 20px 10px rgba(234, 179, 8, 0.8)',
        'custom-red': '0 0 20px 10px rgba(239, 68, 68, 0.8)',
      },
      keyframes: {
        blink: {
          '0%, 100%': { boxShadow: '0 0 0px 0px rgba(0, 0, 0, 0)' }, // No shadow
          '50%': { boxShadow: 'inherit' }, // Full shadow
        },
      },
      animation: {
        blink: 'blink 2s infinite ease-in-out', // Smooth blinking
      },
    },
  },

  plugins: [],
};
