import React, { useState, useEffect, useRef } from 'react';
import {
  Chart as ChartJS,
  CategoryScale,
  LinearScale,
  PointElement,
  LineElement,
  Title,
  Tooltip,
  Legend,
  Filler,
} from 'chart.js';
import { Line } from 'react-chartjs-2';
import { 
  Box, 
  Typography, 
  Paper, 
  IconButton, 
  Grid, 
  Pagination, 
  ToggleButton, 
  ToggleButtonGroup,
  Divider,
  Alert,
  Drawer,
  useMediaQuery,
  useTheme
} from '@mui/material';
import { 
  Maximize2, 
  RefreshCw, 
  Activity, 
  ArrowUpRight, 
  ArrowDownRight, 
  LayoutDashboard, 
  LineChart as ChartIcon,
  Play,
  Pause,
  GripVertical,
  AlertCircle,
  Menu as MenuIcon
} from 'lucide-react';
import { useSelector, useDispatch } from 'react-redux';
import { fetchDevices } from '../features/devices/devicesSlice';
import { togglePaused } from '../features/devices/liveDataSlice';
import { useLiveStatusContext } from '../context/LiveStatusContext';
import LiveGraphSidebar from '../components/LiveGraphSidebar';
import LoadingIcon from '../components/LoadingIcon';

ChartJS.register(
  CategoryScale,
  LinearScale,
  PointElement,
  LineElement,
  Title,
  Tooltip,
  Legend,
  Filler
);

const COLORS = [
  '#f97316', '#3b82f6', '#10b981', '#8b5cf6', 
  '#f59e0b', '#6366f1', '#ec4899', '#14b8a6', 
  '#ef4444', '#84cc16', '#06b6d4', '#d946ef'
];

const CryptoChartTest = () => {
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
    isPaused 
  } = useSelector((state) => state.liveData);

  const togglePause = () => dispatch(togglePaused());
  
  const { 
    selectedSlaves, 
    setSelectedSlaves, 
    selectedParams, 
    setSelectedParams,
    paramColors,
    setParamColors
  } = useLiveStatusContext();

  const [viewMode, setViewMode] = useState('dashboard');
  const [activePageIndex, setActivePageIndex] = useState(0);
  const [draggedIndex, setDraggedIndex] = useState(null);
  const [dragOverIndex, setDragOverIndex] = useState(null);

  const [customCardOrders, setCustomCardOrders] = useState(() => {
    const saved = localStorage.getItem('crypto_test_card_orders');
    return saved ? JSON.parse(saved) : {};
  });

  useEffect(() => {
    localStorage.setItem('crypto_test_card_orders', JSON.stringify(customCardOrders));
  }, [customCardOrders]);

  useEffect(() => {
    dispatch(fetchDevices());
  }, [dispatch]);

  const hasInitialized = useRef(false);


  const activeSlaveKey = selectedSlaves.length > 0 ? (selectedSlaves[activePageIndex] || selectedSlaves[0]) : null;
  const activeDevice = devices.find((_, i) => `SLAVE_${i + 1}` === activeSlaveKey);
  const activeDataHistory = dataHistory[activeSlaveKey] || [];
  const activeCurrentData = currentData[activeSlaveKey] || {};

  const handleViewChange = (event, nextView) => {
    if (nextView !== null) setViewMode(nextView);
  };

  const handlePageChange = (event, value) => {
    setActivePageIndex(value - 1);
  };

  const currentSelectedParams = (selectedParams[activeSlaveKey] || [])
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

  const getChartOptions = (label, color, height = 300, showXAxis = true) => ({
    responsive: true,
    maintainAspectRatio: false,
    animation: { duration: 800 },
    scales: {
      x: {
        grid: { display: true, color: 'rgba(0, 0, 0, 0.05)' }, // Light grid
        ticks: {
          color: '#6b7280', // Darker gray for light theme
          font: { size: 10 },
          maxRotation: 0,
          autoSkip: true,
          maxTicksLimit: 10,
          display: showXAxis,
        },
      },
      y: {
        position: 'right',
        grid: { display: true, color: 'rgba(0, 0, 0, 0.05)' }, // Light grid
        ticks: { color: '#6b7280', font: { size: 10, family: 'monospace' } }, // Darker gray
      },
    },
    plugins: {
      legend: { display: false },
      tooltip: {
        enabled: true,
        mode: 'index',
        intersect: false,
        backgroundColor: 'rgba(255, 255, 255, 0.95)', // White tooltip
        titleColor: '#111827',
        bodyColor: '#4b5563',
        borderColor: '#e5e7eb',
        borderWidth: 1,
        padding: 12,
        displayColors: false,
      },
    },
    hover: { mode: 'index', intersect: false },
    interaction: { mode: 'index', axis: 'x', intersect: false },
  });

  const crosshairPlugin = {
    id: 'crosshair',
    afterDraw: (chart) => {
      if (chart.tooltip?._active?.length) {
        const { ctx, chartArea: { top, bottom, left, right } } = chart;
        const activePoint = chart.tooltip._active[0];
        const x = activePoint.element.x;
        const y = activePoint.element.y;
        ctx.save();
        ctx.beginPath();
        ctx.setLineDash([5, 5]);
        ctx.moveTo(x, top);
        ctx.lineTo(x, bottom);
        ctx.moveTo(left, y);
        ctx.lineTo(right, y);
        ctx.lineWidth = 1;
        ctx.strokeStyle = 'rgba(0, 0, 0, 0.2)'; // Darker crosshair for light theme
        ctx.stroke();
        ctx.restore();
      }
    },
  };

  const renderCryptoChart = (pKey, label, color, height = 300, showXAxis = true) => {
    const chartData = {
      labels: activeDataHistory.map(d => d.time),
      datasets: [{
        label: label,
        data: activeDataHistory.map(d => d[pKey]),
        fill: true,
        borderColor: color,
        backgroundColor: (context) => {
          const chart = context.chart;
          const { ctx, chartArea } = chart;
          if (!chartArea) return null;
          const gradient = ctx.createLinearGradient(0, chartArea.top, 0, chartArea.bottom);
          gradient.addColorStop(0, `${color}66`);
          gradient.addColorStop(1, `${color}00`);
          return gradient;
        },
        borderWidth: 2,
        pointRadius: 0,
        pointHoverRadius: 5,
        tension: 0.4,
      }],
    };

    return (
      <Box sx={{ height, position: 'relative' }}>
        <Line 
          data={chartData} 
          options={getChartOptions(label, color, height, showXAxis)} 
          plugins={[crosshairPlugin]} 
        />
      </Box>
    );
  };

  const renderCompareChart = () => {
    const chartData = {
      labels: activeDataHistory.map(d => d.time),
      datasets: currentSelectedParams.map((p, idx) => {
        const color = paramColors[p.key] || COLORS[idx % COLORS.length];
        return {
          label: p.label,
          data: activeDataHistory.map(d => d[p.key]),
          fill: false,
          borderColor: color,
          borderWidth: 2,
          pointRadius: 0,
          pointHoverRadius: 5,
          tension: 0.4,
        };
      }),
    };

    return (
      <Paper sx={{ p: 2, bgcolor: '#fff', border: '1px solid #e5e7eb', borderRadius: 2 }}>
        <Box sx={{ display: 'flex', alignItems: 'center', gap: 1, mb: 2 }}>
          <Activity size={18} style={{ color: '#f97316' }} />
          <Typography variant="caption" sx={{ color: '#6b7280', fontWeight: 'bold', textTransform: 'uppercase' }}>
            COMPARE PARAMETERS
          </Typography>
        </Box>
        <Box sx={{ display: 'flex', flexWrap: 'wrap', gap: 2, mb: 2 }}>
          {currentSelectedParams.map((p, idx) => {
            const color = paramColors[p.key] || COLORS[idx % COLORS.length];
            return (
            <Box key={p.key} sx={{ display: 'flex', alignItems: 'center', gap: 0.5 }}>
              <Box sx={{ width: 8, height: 8, borderRadius: '50%', bgcolor: color }} />
              <Typography variant="caption" sx={{ color: '#4b5563' }}>
                {p.label}: <Typography component="span" variant="caption" sx={{ fontWeight: 'bold' }}>
                  {activeCurrentData[p.key]?.toFixed(2) || '0.00'}
                </Typography>
              </Typography>
            </Box>
          )})}
        </Box>
        <Box sx={{ height: 500, position: 'relative' }}>
          <Line 
            data={chartData} 
            options={getChartOptions('Compare', '#000', 500, true)} 
            plugins={[crosshairPlugin]} 
          />
        </Box>
      </Paper>
    );
  };

  if (loading && Object.keys(dataHistory).length === 0) {
    return (
      <Box sx={{ display: 'flex', justifyContent: 'center', alignItems: 'center', height: '80vh', bgcolor: '#f9fafb' }}>
        <LoadingIcon />
      </Box>
    );
  }

  const handleDragStart = (e, index) => {
    setDraggedIndex(index);
    e.dataTransfer.setData('sourceIndex', index);
  };

  const handleDragOver = (e, index) => {
    e.preventDefault();
    if (dragOverIndex !== index) setDragOverIndex(index);
  };

  const handleDrop = (e, targetIndex) => {
    e.preventDefault();
    const sourceIndex = parseInt(e.dataTransfer.getData('sourceIndex'));
    if (sourceIndex === targetIndex || isNaN(sourceIndex)) return;
    const newParamsOrder = [...currentSelectedParams];
    const [movedItem] = newParamsOrder.splice(sourceIndex, 1);
    newParamsOrder.splice(targetIndex, 0, movedItem);
    setCustomCardOrders(prev => ({ ...prev, [activeSlaveKey]: newParamsOrder.map(p => p.key) }));
    setDraggedIndex(null);
    setDragOverIndex(null);
  };

  const sidebarContent = (
    <LiveGraphSidebar 
      devices={devices}
      availableSlaves={availableSlaves}
      currentData={currentData}
      selectedSlaves={selectedSlaves}
      setSelectedSlaves={setSelectedSlaves}
      selectedParams={selectedParams}
      setSelectedParams={setSelectedParams}
      paramColors={paramColors}
      setParamColors={setParamColors}
    />
  );

  return (
    <Box sx={{ display: 'flex', height: 'calc(100vh - 64px)', bgcolor: '#f9fafb', color: '#111827', overflow: 'hidden', position: 'relative' }}>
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

      <Box sx={{ flexGrow: 1, display: 'flex', flexDirection: 'column', overflow: 'hidden', height: '100%' }}>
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
        {/* Header Section */}
        <Box sx={{ display: 'flex', justifyContent: 'space-between', alignItems: 'center', mb: 3, flexWrap: 'wrap', gap: 2 }}>
          <Box>
            <Typography variant="h5" sx={{ fontWeight: 'black', color: '#111827', letterSpacing: 1, textTransform: 'uppercase' }}>
              Dashboard 
            </Typography>
            {activeSlaveKey && (
              <Typography variant="caption" sx={{ fontWeight: 'bold', color: '#f97316' }}>
                LIVE FEED: {activeDevice?.name || activeSlaveKey} ({activeSlaveKey})
              </Typography>
            )}
          </Box>

          <Box sx={{ display: 'flex', alignItems: 'center', gap: 2 }}>
            <ToggleButton
              value="check"
              selected={isPaused}
              onChange={() => dispatch(togglePaused())}
              size="small"
              sx={{ 
                height: 36,
                color: isPaused ? '#ef4444' : '#10b981', 
                borderColor: '#e5e7eb',
                '&.Mui-selected': { bgcolor: isPaused ? 'rgba(239, 68, 68, 0.1)' : 'rgba(16, 185, 129, 0.1)', color: isPaused ? '#ef4444' : '#10b981' }
              }}
            >
              {isPaused ? <Play size={18} style={{ marginRight: 8 }} /> : <Pause size={18} style={{ marginRight: 8 }} />}
              {isPaused ? "RESUME" : "PAUSE"}
            </ToggleButton>

            <ToggleButtonGroup
              value={viewMode}
              exclusive
              onChange={handleViewChange}
              size="small"
              sx={{ bgcolor: '#fff', border: '1px solid #e5e7eb', height: 36 }}
            >
              <ToggleButton value="dashboard" sx={{ color: '#6b7280', px: 2, '&.Mui-selected': { color: '#f97316', bgcolor: '#f3f4f6' } }}>
                <LayoutDashboard size={18} style={{ marginRight: 8 }} /> GRID
              </ToggleButton>
              <ToggleButton value="single" sx={{ color: '#6b7280', px: 2, '&.Mui-selected': { color: '#f97316', bgcolor: '#f3f4f6' } }}>
                <ChartIcon size={18} style={{ marginRight: 8 }} /> SELECTED
              </ToggleButton>
              <ToggleButton value="compare" sx={{ color: '#6b7280', px: 2, '&.Mui-selected': { color: '#f97316', bgcolor: '#f3f4f6' } }}>
                <Activity size={18} style={{ marginRight: 8 }} /> COMPARE
              </ToggleButton>
            </ToggleButtonGroup>
          </Box>
        </Box>

        {selectedSlaves.length === 0 ? (
          <Box sx={{ flexGrow: 1, display: 'flex', justifyContent: 'center', alignItems: 'center' }}>
            <Paper sx={{ p: 4, textAlign: 'center', maxWidth: 400, bgcolor: '#fff', border: '1px solid #e5e7eb', borderRadius: 2 }}>
              <AlertCircle size={48} color="#9ca3af" style={{ margin: '0 auto 16px' }} />
              <Typography variant="h6" color="#111827" sx={{ fontWeight: 'bold' }}>NO DEVICE SELECTED</Typography>
              <Typography variant="body2" color="#6b7280">Select a device from the sidebar.</Typography>
            </Paper>
          </Box>
        ) : (
          <>
            {selectedSlaves.length > 1 && (
              <Box sx={{ display: 'flex', justifyContent: 'center', mb: 3 }}>
                <Pagination 
                  count={selectedSlaves.length} 
                  page={activePageIndex + 1} 
                  onChange={handlePageChange} 
                  color="primary"
                  size="small"
                  sx={{ '& .MuiPaginationItem-root': { color: '#9ca3af' }, '& .Mui-selected': { bgcolor: '#f97316 !important', color: '#fff' } }}
                />
              </Box>
            )}

            <Box sx={{ flexGrow: 1 }}>
              {viewMode === 'compare' && currentSelectedParams.length > 0 ? (
                renderCompareChart()
              ) : (
                <Grid container spacing={2}>
                  {currentSelectedParams.length === 0 ? (
                    <Grid item xs={12}>
                      <Paper sx={{ p: 6, textAlign: 'center', bgcolor: '#fff', border: '2px dashed #e5e7eb' }}>
                      <Typography color="#9ca3af">Select parameters from the sidebar to view graphs.</Typography>
                    </Paper>
                  </Grid>
                ) : (
                  currentSelectedParams.map((p, idx) => {
                    const color = paramColors[p.key] || COLORS[idx % COLORS.length];
                    return (
                    <Grid 
                      item 
                      xs={12} 
                      sm={viewMode === 'single' ? (currentSelectedParams.length === 1 ? 12 : 6) : 6} 
                      md={viewMode === 'single' ? (currentSelectedParams.length === 1 ? 12 : 6) : 4} 
                      lg={viewMode === 'single' ? (currentSelectedParams.length === 1 ? 12 : 6) : 3}
                      key={p.key}
                      onDragOver={(e) => handleDragOver(e, idx)}
                      onDrop={(e) => handleDrop(e, idx)}
                    >
                      <Paper sx={{ 
                        p: 2, 
                        bgcolor: '#fff', 
                        border: dragOverIndex === idx ? '2px solid #f97316' : '1px solid #e5e7eb', 
                        borderRadius: 2,
                        cursor: 'move',
                        transition: 'all 0.2s ease',
                        '&:hover': { transform: 'translateY(-2px)', boxShadow: '0 4px 12px rgba(0,0,0,0.05)' }
                      }}
                      draggable
                      onDragStart={(e) => handleDragStart(e, idx)}
                      onDragEnd={() => { setDraggedIndex(null); setDragOverIndex(null); }}
                      >
                        <Box sx={{ display: 'flex', justifyContent: 'space-between', alignItems: 'center', mb: 2 }}>
                          <Box sx={{ display: 'flex', alignItems: 'center', gap: 1 }}>
                            <GripVertical size={14} color="#d1d5db" />
                            <Typography variant="caption" sx={{ color: '#6b7280', fontWeight: 'bold', textTransform: 'uppercase' }}>{p.label}</Typography>
                          </Box>
                          <Typography variant="h6" sx={{ color: color, fontWeight: 'black', fontFamily: 'monospace' }}>
                            {activeCurrentData[p.key]?.toFixed(2) || '0.00'}
                          </Typography>
                        </Box>
                        {renderCryptoChart(p.key, p.label, color, viewMode === 'single' ? 300 : 180, viewMode === 'single')}
                      </Paper>
                    </Grid>
                  )})
                )}
                </Grid>
              )}
            </Box>
          </>
        )}

        {error && (
          <Box sx={{ mt: 'auto', pt: 2 }}>
            <Alert severity="error" variant="filled" sx={{ borderRadius: 1, bgcolor: '#ef4444', color: '#fff' }}>
              <Box sx={{ display: 'flex', alignItems: 'center', gap: 1 }}>
                <AlertCircle size={18} />
                <Typography variant="body2">Warning: {error} - Check device connection for {activeSlaveKey}</Typography>
              </Box>
            </Alert>
          </Box>
        )}
        </Box>
      </Box>
    </Box>
  );
};

export default CryptoChartTest;
