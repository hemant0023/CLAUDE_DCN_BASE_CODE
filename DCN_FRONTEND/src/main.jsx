import { Provider } from 'react-redux';
import { createRoot } from 'react-dom/client';
import { DeviceProvider } from "./context/DeviceContext.jsx";
import './index.css'
import store from './store.js';
import App from './App.jsx'

createRoot(document.getElementById('root')).render(

  <Provider store={store}>
    <DeviceProvider>
      <App />
    </DeviceProvider>
  </Provider>
 
)
