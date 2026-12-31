import React, { useState, useEffect } from 'react';
import { useLiveStatusContext } from '../context/LiveStatusContext';
import LoadingIcon from '../components/LoadingIcon';
import JsonResponse from '../components/JsonResponse';
import LiveStatusSidebar from '../components/LiveStatusSidebar';
import CombineBatchConfigure from '../components/GenericDeviceCard/CombineBatchConfigure';
import { useSelector, useDispatch } from 'react-redux';
import { fetchDevices } from '../features/devices/devicesSlice';
import { resetLiveData } from '../features/devices/liveDataSlice';
import { Box, Paper, Pagination, Drawer, IconButton, useMediaQuery, useTheme, Typography } from '@mui/material';
import { Menu as MenuIcon, Filter } from 'lucide-react';

// New Modular Components
import LiveHeader from '../components/Live/LiveHeader';
import LiveStatusGrid from '../components/Live/LiveStatusGrid';
import DeviceCardResolver from '../components/Live/DeviceCardResolver';

const Live = () => {
  const dispatch = useDispatch();
  const theme = useTheme();
  const isMobile = useMediaQuery(theme.breakpoints.down('lg'));
  const [isDrawerOpen, setIsDrawerOpen] = useState(false);

  const { devices } = useSelector((state) => state.devices);
  const { 
    svResponse, 
    responseData, 
    selectedSlaves, 
    setSelectedSlaves, 
    selectedParams, 
    setSelectedParams 
  } = useLiveStatusContext();
  
  const { 
    currentData, 
    loading, 
    availableSlaves, 
    rawData: data, 
    error,
    isConnected
  } = useSelector((state) => state.liveData);
  
  const [page, setPage] = useState(1);
  const [showBatchModal, setShowBatchModal] = useState(false);
  const ITEMS_PER_PAGE = isMobile ? 4 : 8;

  // Reset data and selections when leaving the page to prevent stale states on return
  useEffect(() => {
    return () => {
      dispatch(resetLiveData());
      setSelectedSlaves([]);
    };
  }, [dispatch, setSelectedSlaves]);

  // Initial fetch of devices for sidebar
  useEffect(() => {
    dispatch(fetchDevices());
  }, [dispatch]);

  // Memoized slave data processing
  const { allSlaveData, totalPages, paginatedData } = React.useMemo(() => {
    if (!data) return { allSlaveData: [], totalPages: 0, paginatedData: [] };

    const availableSlaveKeys = Object.keys(data)
      .filter(key => key.startsWith('SLAVE_') && typeof data[key] === 'object')
      .sort((a, b) => {
        const numA = parseInt(a.split('_')[1]);
        const numB = parseInt(b.split('_')[1]);
        return numA - numB;
      });

    const processedSlaves = availableSlaveKeys.map(key => ({ 
      key, 
      data: data[key], 
      isSelected: selectedSlaves.includes(key) 
    }));

    const total = Math.ceil(processedSlaves.length / ITEMS_PER_PAGE);
    const start = (page - 1) * ITEMS_PER_PAGE;
    const paginated = processedSlaves.slice(start, start + ITEMS_PER_PAGE);

    return { 
      allSlaveData: processedSlaves, 
      totalPages: total, 
      paginatedData: paginated 
    };
  }, [data, selectedSlaves, page, ITEMS_PER_PAGE]);

  const handleBatchClick = () => {
    if (selectedSlaves.length === 0) return;
    setShowBatchModal(true);
    if (isMobile) setIsDrawerOpen(false);
  };

  const handlePageChange = (event, value) => {
    setPage(value);
  };

  if (!data) {
    return (
      <Box sx={{ display: 'flex', justifyContent: 'center', alignItems: 'center', mt: 24 }}>
        <LoadingIcon />
      </Box>
    );
  }

  if (!data || data?.SLAVE_COUNT === 0) {
    return (
      <Box sx={{ 
        textAlign: 'center', 
        mt: 10, 
        color: '#ef4444', 
        fontWeight: 'bold', 
        textTransform: 'uppercase', 
        letterSpacing: 2 
      }}>
        No Device Available
      </Box>
    );
  }

  const sidebarContent = (
    <LiveStatusSidebar 
      devices={devices}
      availableSlaves={availableSlaves}
      currentData={currentData}
      selectedSlaves={selectedSlaves}
      setSelectedSlaves={setSelectedSlaves}
      selectedParams={selectedParams}
      setSelectedParams={setSelectedParams}
      dcnName={data?.DCN_NAME}
      showParameters={false}
      showBatchButton={true}
      onBatchClick={handleBatchClick}
    />
  );

  return (
    <Box sx={{ 
        display: 'flex', 
        height: 'calc(100vh - 64px)', 
        backgroundColor: '#f9fafb', 
        overflow: 'hidden',
        position: 'relative'
    }}>
      {/* Desktop Sidebar */}
      {!isMobile && (
        <Box sx={{ width: 300, flexShrink: 0, height: '100%' }}>
          {sidebarContent}
        </Box>
      )}

      {/* Mobile Drawer */}
      <Drawer
        anchor="left"
        open={isDrawerOpen}
        onClose={() => setIsDrawerOpen(false)}
        sx={{
          '& .MuiDrawer-paper': { width: 300, boxSizing: 'border-box' },
          display: { lg: 'none' }
        }}
      >
        {sidebarContent}
      </Drawer>

      <Box sx={{ 
          flexGrow: 1, 
          display: 'flex', 
          flexDirection: 'column',
          height: '100%',
          overflow: 'hidden',
          position: 'relative' // Ensure overlay is positioned correctly
      }}>
        {/* Connection Lost Overlay */}
        {!isConnected && (
          <Box sx={{
            position: 'absolute',
            inset: 0,
            zIndex: 20,
            display: 'flex',
            flexDirection: 'column',
            alignItems: 'center',
            justifyContent: 'center',
            bgcolor: 'rgba(255, 255, 255, 0.3)',
            pointerEvents: 'none'
          }}>
             <Box sx={{ 
               p: 3, 
               bgcolor: 'white', 
               borderRadius: 2, 
               boxShadow: '0 10px 25px -5px rgba(0, 0, 0, 0.1)',
               border: '1px solid #fee2e2',
               display: 'flex',
               flexDirection: 'column',
               alignItems: 'center',
               gap: 1
             }}>
               <Typography variant="h6" sx={{ color: '#ef4444', fontWeight: 'bold' }}>CONNECTION LOST</Typography>
               <Typography variant="body2" sx={{ color: '#6b7280' }}>Attempting to reconnect to ESP32...</Typography>
             </Box>
          </Box>
        )}

        <Box sx={{
          display: 'flex',
          flexDirection: 'column',
          height: '100%',
          filter: !isConnected ? 'blur(4px)' : 'none',
          pointerEvents: !isConnected ? 'none' : 'auto',
          transition: 'filter 0.3s ease'
        }}>
          {/* Mobile Header */}
          {isMobile && (
            <Box sx={{ 
              p: 2, 
              display: 'flex', 
              alignItems: 'center', 
              justifyContent: 'space-between',
              bgcolor: 'white',
              borderBottom: '1px solid #e5e7eb',
              position: 'sticky',
              top: 0,
              zIndex: 5
            }}>
              <Box sx={{ display: 'flex', alignItems: 'center', gap: 1.5 }}>
                <IconButton 
                  onClick={() => setIsDrawerOpen(true)}
                  sx={{ color: '#111827', bgcolor: '#f3f4f6' }}
                >
                  <MenuIcon size={20} />
                </IconButton>
                <Typography variant="subtitle1" sx={{ fontWeight: 'black', color: '#111827', textTransform: 'uppercase', letterSpacing: 1 }}>
                  Live Status
                </Typography>
              </Box>
              <Box sx={{ display: 'flex', alignItems: 'center', gap: 1 }}>
                  <Typography variant="caption" sx={{ fontWeight: 'bold', color: '#f97316', bgcolor: 'rgba(249, 115, 22, 0.1)', px: 1, py: 0.5, borderRadius: 1 }}>
                      {availableSlaves.length} ACTIVE
                  </Typography>
              </Box>
            </Box>
          )}

          <Box sx={{ 
              flexGrow: 1, 
              p: { xs: 2, sm: 3 }, 
              overflowY: 'auto',
              customScrollbar: true
          }}>
            <LiveStatusGrid>
              {paginatedData.map((entry) => (
                <DeviceCardResolver 
                  key={entry.key}
                  slave={entry.data}
                  dcnName={data?.DCN_NAME}
                  isSelected={entry.isSelected}
                />
              ))}
            </LiveStatusGrid>

            {totalPages > 1 && (
              <Box sx={{ 
                display: 'flex', 
                justifyContent: 'center', 
                mt: 4, 
                mb: 2,
                pb: 2 
              }}>
                <Pagination 
                  count={totalPages} 
                  page={page} 
                  onChange={handlePageChange} 
                  color="primary"
                  variant="outlined"
                  shape="rounded"
                  size={isMobile ? "small" : "medium"}
                  sx={{
                    '& .MuiPaginationItem-root': {
                      fontWeight: 'bold',
                    }
                  }}
                />
              </Box>
            )}
          </Box>
        </Box>
      </Box>

      {/* Modal Overlay for JSON Response */}
      {svResponse && (
        <Box sx={{ 
          zIndex: 50, 
          position: 'fixed', 
          inset: 0, 
          display: 'flex', 
          alignItems: 'center', 
          justifyContent: 'center', 
          bgcolor: 'rgba(0, 0, 0, 0.8)',
          backdropFilter: 'blur(4px)'
        }}>
          <Box sx={{ width: '100%', maxWidth: '2xl', px: 4, display: 'flex', justifyContent: 'center' }}>
            <JsonResponse responseData={responseData} />
          </Box>
        </Box>
      )}

      {/* Unified Batch Configure Modal */}
      {showBatchModal && (
        <CombineBatchConfigure 
          selectedSlaves={allSlaveData.filter(s => s.isSelected).map(s => s.data)}
          DCN_NAME={data?.DCN_NAME}
          onClose={() => setShowBatchModal(false)}
        />
      )}
    </Box>
  );
};

export default Live;
