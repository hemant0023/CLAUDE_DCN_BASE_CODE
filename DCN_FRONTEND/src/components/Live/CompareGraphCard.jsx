import React from 'react';
import { Box, Paper, Typography } from '@mui/material';
import { LineChart } from '@mui/x-charts/LineChart';
import { Activity } from 'lucide-react';

const COLORS = [
  '#f97316', '#3b82f6', '#10b981', '#8b5cf6', 
  '#f59e0b', '#6366f1', '#ec4899', '#14b8a6', 
  '#ef4444', '#84cc16', '#06b6d4', '#d946ef'
];

const CompareGraphCard = ({ 
  params, 
  dataHistory, 
  currentData,
  height = 500,
  showXAxis = true
}) => {
  const xData = dataHistory.map(d => d.time);

  const series = params.map((p, idx) => ({
    data: dataHistory.map(d => d[p.key]),
    label: p.label,
    color: COLORS[idx % COLORS.length],
    showMark: dataHistory.length < 10,
    area: false,
    curve: 'linear',
  }));

  const renderChart = () => {
    if (dataHistory.length === 0) {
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
        series={series}
        height={height}
        margin={{ left: 60, right: 20, top: 40, bottom: showXAxis ? 80 : 30 }}
        sx={{
          '.MuiLineElement-root': { strokeWidth: 2 },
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
      sx={{ 
        p: 2, 
        bgcolor: '#fff', 
        border: '1px solid #e5e7eb', 
        borderRadius: 3,
        transition: 'all 0.2s ease',
        '&:hover': {
          boxShadow: '0 4px 20px rgba(0,0,0,0.05)'
        }
      }}
    >
      <Box sx={{ display: 'flex', justifyContent: 'space-between', alignItems: 'center', mb: 1 }}>
        <Box sx={{ display: 'flex', alignItems: 'center', gap: 1 }}>
          <Activity size={18} style={{ color: '#f97316' }} />
          <Typography variant="caption" sx={{ color: '#6b7280', fontWeight: 'bold', textTransform: 'uppercase' }}>
            COMPARE PARAMETERS
          </Typography>
        </Box>
      </Box>
      
      <Box sx={{ display: 'flex', flexWrap: 'wrap', gap: 2, mb: 1 }}>
        {params.map((p, idx) => (
          <Box key={p.key} sx={{ display: 'flex', alignItems: 'center', gap: 0.5 }}>
            <Box sx={{ width: 8, height: 8, borderRadius: '50%', bgcolor: COLORS[idx % COLORS.length] }} />
            <Typography variant="caption" sx={{ color: '#4b5563' }}>
              {p.label}: <Typography component="span" variant="caption" sx={{ fontWeight: 'bold' }}>
                {typeof currentData[p.key] === 'number' ? currentData[p.key].toFixed(2) : '0.00'}
              </Typography>
            </Typography>
          </Box>
        ))}
      </Box>

      {renderChart()}
    </Paper>
  );
};

export default React.memo(CompareGraphCard);
