import React, { useState, useEffect, useRef } from 'react';
import { 
    Box, 
    Typography, 
    Paper, 
    Grid, 
    ToggleButton, 
    ToggleButtonGroup, 
    Pagination,
    Alert,
    Drawer,
    IconButton,
    useMediaQuery,
    useTheme
} from '@mui/material';
import { useSelector, useDispatch } from 'react-redux';
import { fetchDevices } from '../features/devices/devicesSlice';
import { togglePaused } from '../features/devices/liveDataSlice';
import LoadingIcon from '../components/LoadingIcon';
import LiveGraphSidebar from '../components/LiveGraphSidebar';
import { LayoutDashboard, LineChart as ChartIcon, AlertCircle, Play, Pause, Menu as MenuIcon } from 'lucide-react';
import { useLiveStatusContext } from '../context/LiveStatusContext';

// New Modular Components
import LiveHeader from '../components/Live/LiveHeader';
import GraphCard from '../components/Live/GraphCard';
import DraggableGraphGrid from '../components/Live/DraggableGraphGrid';

const LiveGraphPage = () => {
    const dispatch = useDispatch();
    const theme = useTheme();
    const isMobile = useMediaQuery(theme.breakpoints.down('lg'));
    const [isDrawerOpen, setIsDrawerOpen] = useState(false);

    const { devices } = useSelector((state) => state.devices);
    const { 
        dataHistory, 
        currentData, 
        error, 
        loading, 
        availableSlaves,
        isPaused,
        isConnected
    } = useSelector((state) => state.liveData);
    
    const { 
        selectedSlaves, 
        setSelectedSlaves, 
        selectedParams, 
        setSelectedParams 
    } = useLiveStatusContext();
    
    const [viewMode, setViewMode] = useState(() => localStorage.getItem('live_graph_view_mode') || 'dashboard');
    const [activePageIndex, setActivePageIndex] = useState(0);
    const [customCardOrders, setCustomCardOrders] = useState(() => {
        const saved = localStorage.getItem('live_graph_card_orders');
        return saved ? JSON.parse(saved) : {};
    });

    useEffect(() => {
        localStorage.setItem('live_graph_card_orders', JSON.stringify(customCardOrders));
    }, [customCardOrders]);

    useEffect(() => {
        localStorage.setItem('live_graph_view_mode', viewMode);
    }, [viewMode]);

    useEffect(() => {
        dispatch(fetchDevices());
    }, [dispatch]);

    const hasInitialized = useRef(false);


    const activeSlaveKey = selectedSlaves.length > 0 ? (selectedSlaves[activePageIndex] || selectedSlaves[0]) : null;
    const activeDevice = devices.find((_, i) => `SLAVE_${i + 1}` === activeSlaveKey);
    const activeDataHistory = dataHistory[activeSlaveKey] || [];
    const activeCurrentData = currentData[activeSlaveKey] || {};

    const handleReorder = (sourceIndex, targetIndex) => {
        const currentParams = (selectedParams[activeSlaveKey] || []);
        const orderedParams = [...currentParams].sort((a, b) => {
            const order = customCardOrders[activeSlaveKey] || [];
            return order.indexOf(a) - order.indexOf(b);
        });

        const newOrder = [...orderedParams];
        const [movedItem] = newOrder.splice(sourceIndex, 1);
        newOrder.splice(targetIndex, 0, movedItem);

        setCustomCardOrders(prev => ({
            ...prev,
            [activeSlaveKey]: newOrder
        }));
    };

    const sortedParams = (selectedParams[activeSlaveKey] || [])
        .map(pKey => ({
            key: pKey,
            label: activeCurrentData[`${pKey}_label`] || pKey
        }))
        .sort((a, b) => {
            const order = customCardOrders[activeSlaveKey] || [];
            const indexA = order.indexOf(a.key);
            const indexB = order.indexOf(b.key);
            if (indexA === -1 && indexB === -1) return 0;
            if (indexA === -1) return 1;
            if (indexB === -1) return -1;
            return indexA - indexB;
        });

    const renderCustomActions = () => (
        <Box sx={{ display: 'flex', alignItems: 'center', gap: 2 }}>
            <ToggleButton
                value="check"
                selected={isPaused}
                onChange={() => dispatch(togglePaused())}
                size="small"
                sx={{ 
                    height: 42,
                    color: isPaused ? '#ef4444' : '#10b981', 
                    borderColor: isPaused ? '#ef4444' : '#10b981',
                    borderRadius: 2,
                    px: 2,
                    '&.Mui-selected': { bgcolor: isPaused ? 'rgba(239, 68, 68, 0.1)' : 'rgba(16, 185, 129, 0.1)', color: isPaused ? '#ef4444' : '#10b981' }
                }}
            >
                {isPaused ? <><Play size={18} style={{ marginRight: 8 }} /> RESUME</> : <><Pause size={18} style={{ marginRight: 8 }} /> PAUSE</>}
            </ToggleButton>

            <ToggleButtonGroup
                value={viewMode}
                exclusive
                onChange={(e, next) => next && setViewMode(next)}
                size="small"
                sx={{ bgcolor: '#fff', border: '1px solid #e5e7eb', height: 42, borderRadius: 2 }}
            >
                <ToggleButton value="dashboard" sx={{ color: '#6b7280', px: 2, '&.Mui-selected': { color: '#f97316', bgcolor: '#f3f4f6' } }}>
                    <LayoutDashboard size={18} style={{ marginRight: 8 }} /> DASHBOARD
                </ToggleButton>
                <ToggleButton value="single" sx={{ color: '#6b7280', px: 2, '&.Mui-selected': { color: '#f97316', bgcolor: '#f3f4f6' } }}>
                    <ChartIcon size={18} style={{ marginRight: 8 }} /> SELECTED
                </ToggleButton>
            </ToggleButtonGroup>
        </Box>
    );

    if (loading && Object.keys(dataHistory).length === 0) {
        return (
            <Box sx={{ display: 'flex', justifyContent: 'center', alignItems: 'center', height: '80vh' }}>
                <LoadingIcon />
            </Box>
        );
    }

    const sidebarContent = (
        <LiveGraphSidebar 
            devices={devices}
            availableSlaves={availableSlaves}
            currentData={currentData}
            selectedSlaves={selectedSlaves}
            setSelectedSlaves={setSelectedSlaves}
            selectedParams={selectedParams}
            setSelectedParams={setSelectedParams}
        />
    );

    return (
        <Box sx={{ display: 'flex', height: 'calc(100vh - 64px)', bgcolor: '#f9fafb', overflow: 'hidden', position: 'relative' }}>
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

            <Box sx={{ flexGrow: 1, display: 'flex', flexDirection: 'column', overflow: 'hidden', height: '100%', position: 'relative' }}>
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
                                    Live Graph
                                </Typography>
                            </Box>
                            <Box sx={{ display: 'flex', alignItems: 'center', gap: 1 }}>
                                <Typography variant="caption" sx={{ fontWeight: 'bold', color: '#f97316', bgcolor: 'rgba(249, 115, 22, 0.1)', px: 1, py: 0.5, borderRadius: 1 }}>
                                    {availableSlaves.length} ACTIVE
                                </Typography>
                            </Box>
                        </Box>
                    )}

                    <Box sx={{ flexGrow: 1, p: { xs: 2, sm: 3 }, overflowY: 'auto', display: 'flex', flexDirection: 'column' }}>
                        <LiveHeader 
                        title="Live Graph Monitor"
                        deviceCount={availableSlaves.length}
                        selectedCount={selectedSlaves.length}
                        customActions={renderCustomActions()}
                    />

                    {activeSlaveKey && (
                        <Typography variant="caption" sx={{ fontWeight: 'bold', color: '#f97316', mb: 2, textTransform: 'uppercase' }}>
                            VIEWING: {activeDevice?.name || activeSlaveKey} ({activeSlaveKey})
                        </Typography>
                    )}

                    {selectedSlaves.length === 0 ? (
                        <Box sx={{ flexGrow: 1, display: 'flex', justifyContent: 'center', alignItems: 'center' }}>
                            <Paper sx={{ p: 4, textAlign: 'center', maxWidth: 400, borderRadius: 4, border: '1px solid #e5e7eb' }}>
                                <AlertCircle size={48} color="#9ca3af" style={{ margin: '0 auto 16px' }} />
                                <Typography variant="h6" color="textSecondary" sx={{ fontWeight: 'bold' }}>NO DEVICE SELECTED</Typography>
                                <Typography variant="body2" color="textSecondary">Please select one or more devices from the sidebar to view live graphs.</Typography>
                            </Paper>
                        </Box>
                    ) : (
                        <>
                            {selectedSlaves.length > 1 && (
                                <Box sx={{ display: 'flex', justifyContent: 'center', mb: 3 }}>
                                    <Pagination 
                                        count={selectedSlaves.length} 
                                        page={activePageIndex + 1} 
                                        onChange={(e, v) => setActivePageIndex(v - 1)} 
                                        color="primary"
                                        size="small"
                                    />
                                </Box>
                            )}

                            <Box sx={{ flexGrow: 1 }}>
                                {sortedParams.length === 0 ? (
                                    <Paper sx={{ p: 6, textAlign: 'center', bgcolor: '#fff', border: '2px dashed #e5e7eb', borderRadius: 4 }}>
                                        <Typography color="textSecondary">Select parameters from the sidebar to view graphs.</Typography>
                                    </Paper>
                                ) : viewMode === 'single' ? (
                                    <Grid container spacing={3}>
                                        {sortedParams.map((p, idx) => (
                                            <Grid item xs={12} md={sortedParams.length === 1 ? 12 : 6} key={p.key}>
                                                <GraphCard 
                                                    paramKey={p.key}
                                                    label={p.label}
                                                    dataHistory={activeDataHistory}
                                                    currentValue={activeCurrentData[p.key]}
                                                    colorIndex={idx}
                                                    height={sortedParams.length === 1 ? 450 : 300}
                                                />
                                            </Grid>
                                        ))}
                                    </Grid>
                                ) : (
                                    <DraggableGraphGrid 
                                        items={sortedParams}
                                        onReorder={handleReorder}
                                        renderItem={(p, idx, draggableProps) => (
                                            <GraphCard 
                                                paramKey={p.key}
                                                label={p.label}
                                                dataHistory={activeDataHistory}
                                                currentValue={activeCurrentData[p.key]}
                                                colorIndex={idx}
                                                height={160}
                                                showXAxis={false}
                                                draggableProps={draggableProps}
                                            />
                                        )}
                                    />
                                )}
                            </Box>
                        </>
                    )}

                    {error && (
                        <Box sx={{ mt: 'auto', pt: 2 }}>
                            <Alert severity="error" variant="outlined" sx={{ borderRadius: 2 }}>
                                {error} - Check connection for {activeSlaveKey}
                            </Alert>
                        </Box>
                    )}
                    </Box>
                </Box>
            </Box>
        </Box>
    );
};

export default LiveGraphPage;
