import { useEffect, useRef, useCallback } from 'react';
import { useDispatch, useSelector } from 'react-redux';
import { updateLiveData, setConnected } from '../features/devices/liveDataSlice';
import { BASE_URL } from '../config';

/**
 * Custom hook to manage ESP32 WebSocket connection with robust error handling
 * and exponential backoff reconnection.
 */
export const useLiveWebSocket = (activePaths = []) => {
    const dispatch = useDispatch();
    const { isPaused } = useSelector((state) => state.liveData);
    const locationPath = window.location.pathname; // Using window for stability or pass as arg
    
    const wsRef = useRef(null);
    const reconnectCountRef = useRef(0);
    const reconnectTimeoutRef = useRef(null);
    const isUnmountedRef = useRef(false);

    const isLivePage = activePaths.some(path => 
        locationPath.toLowerCase() === path.toLowerCase()
    );

    const connect = useCallback(() => {
        if (isUnmountedRef.current || !isLivePage || isPaused) return;

        // Construct WebSocket URL
        let wsUrl = '';
        if (BASE_URL) {
            try {
                const url = new URL(BASE_URL);
                wsUrl = `${url.protocol === 'https:' ? 'wss:' : 'ws:'}//${url.host}/PID_LIVE_DATA`;
            } catch (e) {
                console.error("Invalid BASE_URL for WebSocket", e);
                return;
            }
        } else {
            wsUrl = `ws://${window.location.host}/PID_LIVE_DATA`;
        }

        console.log(`Attempting WebSocket connection to: ${wsUrl}`);
        
        const ws = new WebSocket(wsUrl);
        // Using arraybuffer to handle potentially malformed UTF-8 frames manually if needed
        ws.binaryType = 'arraybuffer'; 
        wsRef.current = ws;

        const decoder = new TextDecoder('utf-8', { fatal: false });

        ws.onopen = () => {
            console.log("WebSocket connected successfully");
            reconnectCountRef.current = 0; // Reset retry count
            dispatch(setConnected(true));
        };

        ws.onmessage = (event) => {
            try {
                let dataString;
                if (event.data instanceof ArrayBuffer) {
                    dataString = decoder.decode(event.data);
                } else {
                    dataString = event.data;
                }

                const data = JSON.parse(dataString);
                dispatch(updateLiveData(data));
            } catch (err) {
                // If JSON parse fails, it might be due to invalid characters we just ignored
                console.error("WebSocket data processing error:", err);
            }
        };

        ws.onclose = (event) => {
            if (isUnmountedRef.current) return;
            
            dispatch(setConnected(false));
            
            // Calculate backoff: 2s, 4s, 8s, up to 30s
            const delay = Math.min(Math.pow(2, reconnectCountRef.current) * 1000, 30000);
            console.warn(`WebSocket closed (Code: ${event.code}). Reconnecting in ${delay/1000}s...`);
            
            reconnectCountRef.current += 1;
            reconnectTimeoutRef.current = setTimeout(connect, delay);
        };

        ws.onerror = (err) => {
            console.error("WebSocket transport error:", err);
            // OnError usually precedes OnClose, so we let OnClose handle the reconnection
            ws.close(); 
        };

    }, [dispatch, isLivePage, isPaused]);

    useEffect(() => {
        isUnmountedRef.current = false;
        
        if (isLivePage && !isPaused) {
            connect();
        }

        return () => {
            isUnmountedRef.current = true;
            if (wsRef.current) {
                wsRef.current.onclose = null;
                wsRef.current.onerror = null;
                wsRef.current.onopen = null;
                wsRef.current.onmessage = null;
                wsRef.current.close();
            }
            if (reconnectTimeoutRef.current) {
                clearTimeout(reconnectTimeoutRef.current);
            }
            // Ensure we consider ourselves "connected" (clean state) when leaving live pages
            dispatch(setConnected(true));
        };
    }, [connect, isLivePage, isPaused, dispatch]);

    return {
        isConnected: useSelector(state => state.liveData.isConnected)
    };
};
