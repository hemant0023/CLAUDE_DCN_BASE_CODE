import React from 'react';
import { Box, Paper, Typography } from '@mui/material';
import { LineChart } from '@mui/x-charts/LineChart';
import { GripVertical } from 'lucide-react';

const COLORS = [
  '#f97316', '#3b82f6', '#10b981', '#8b5cf6', 
  '#f59e0b', '#6366f1', '#ec4899', '#14b8a6', 
  '#ef4444', '#84cc16', '#06b6d4', '#d946ef'
];

const GraphCard = ({ 
  paramKey, 
  label, 
  dataHistory, 
  currentValue, 
  colorIndex,
  height = 300,
  showXAxis = true,
  draggableProps = {}
}) => {
  const color = COLORS[colorIndex % COLORS.length];
  const seriesData = dataHistory.map(d => d[paramKey]);
  const xData = dataHistory.map(d => d.time);

  const renderChart = () => {
    if (seriesData.length === 0) {
      return (
        <Box sx={{ 
          height, 
          display: 'flex', 
          justifyContent: 'center', 
          alignItems: 'center', 
          bgcolor: '#f9fafb', 
          borderRadius: 2,
          border: '1px dashed #e5e7eb'
        }}>
          <Typography variant="caption" sx={{ color: '#9ca3af', fontWeight: 'bold' }}>
            WAITING FOR DATA...
          </Typography>
        </Box>
      );
    }

    return (
      <LineChart
        xAxis={[{ 
          data: xData, 
          scaleType: 'band',
          label: showXAxis ? 'TIME' : '',
          hideTooltip: !showXAxis,
          tickLabelStyle: showXAxis ? { fontSize: 10, angle: 45, textAnchor: 'start' } : { display: 'none' }
        }]}
        leftAxis={[{
          label: label,
          labelStyle: { fontSize: 10, fontWeight: 'bold' }
        }]}
        series={[
          {
            data: seriesData,
            label: label,
            color: color,
            showMark: dataHistory.length < 10,
            area: true,
          },
        ]}
        height={height}
        margin={{ left: 60, right: 20, top: 40, bottom: showXAxis ? 80 : 20 }}
        sx={{
          '.MuiLineElement-root': { strokeWidth: 2 },
          '.MuiAreaElement-root': { fillOpacity: 0.1 },
          '& .MuiChartsAxis-label': { fill: '#6b7280' },
          '& .MuiChartsAxis-line, & .MuiChartsAxis-tick': {
            display: showXAxis ? 'block' : 'none'
          }
        }}
      />
    );
  };

  return (
    <Paper 
      {...draggableProps}
      sx={{ 
        p: 2, 
        bgcolor: '#fff', 
        border: '1px solid #e5e7eb', 
        borderRadius: 3,
        transition: 'all 0.2s ease',
        '&:hover': {
          transform: 'translateY(-2px)',
          boxShadow: '0 4px 20px rgba(0,0,0,0.05)'
        },
        ...draggableProps.sx
      }}
    >
      <Box sx={{ display: 'flex', justifyContent: 'space-between', alignItems: 'center', mb: 1 }}>
        <Box sx={{ display: 'flex', alignItems: 'center', gap: 1 }}>
          {draggableProps.draggable && <GripVertical size={16} style={{ color: '#d1d5db', cursor: 'move' }} />}
          <Typography variant="caption" sx={{ color: '#6b7280', fontWeight: 'bold', textTransform: 'uppercase' }}>
            {label}
          </Typography>
        </Box>
        <Typography variant="h6" sx={{ color: color, fontWeight: 'black' }}>
          {typeof currentValue === 'number' ? currentValue.toFixed(2) : '0.00'}
        </Typography>
      </Box>
      {renderChart()}
    </Paper>
  );
};

export default React.memo(GraphCard);
