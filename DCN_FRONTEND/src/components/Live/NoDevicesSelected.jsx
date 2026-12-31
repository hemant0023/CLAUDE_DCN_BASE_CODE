import React from 'react';
import { Box, Paper, Typography } from '@mui/material';
import { LayoutPanelLeft } from 'lucide-react';

const NoDevicesSelected = () => {
  return (
    <Box sx={{ 
      flexGrow: 1, 
      display: 'flex', 
      justifyContent: 'center', 
      alignItems: 'center',
      minHeight: '60vh'
    }}>
      <Paper 
        elevation={0}
        sx={{ 
          p: 6, 
          textAlign: 'center', 
          maxWidth: 450,
          borderRadius: 4,
          border: '1px solid #e5e7eb',
          bgcolor: '#fff',
          display: 'flex',
          flexDirection: 'column',
          alignItems: 'center',
          gap: 2
        }}
      >
        <Box sx={{ 
          p: 2, 
          bgcolor: '#fff7ed', 
          borderRadius: '50%',
          color: '#f97316',
          mb: 1
        }}>
          <LayoutPanelLeft size={48} />
        </Box>
        <Typography variant="h6" sx={{ fontWeight: 'bold', color: '#111827' }}>
          No Devices Selected
        </Typography>
        <Typography variant="body2" sx={{ color: '#6b7280', lineHeight: 1.6 }}>
          Select one or more devices from the sidebar to start monitoring real-time data and perform batch configurations.
        </Typography>
      </Paper>
    </Box>
  );
};

export default NoDevicesSelected;
