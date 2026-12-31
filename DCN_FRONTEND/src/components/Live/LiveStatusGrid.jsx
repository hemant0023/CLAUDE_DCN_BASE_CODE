import React from 'react';
import { Box } from '@mui/material';

const LiveStatusGrid = ({ children }) => {
  return (
    <Box 
      sx={{ 
        display: 'grid',
        gridTemplateColumns: {
          xs: '1fr',           // 1 column on small mobile
          sm: 'repeat(2, 1fr)', // 2 columns on tablets
          md: 'repeat(2, 1fr)', // 2 columns on small laptops/large tablets (sidebar is hidden)
          lg: 'repeat(4, 1fr)', // 4 columns on desktop (sidebar is visible)
          xl: 'repeat(4, 1fr)'
        },
        gap: 2,
        width: '100%',
        pb: 3,
        justifyItems: 'center'
      }}
    >
      {children}
    </Box>
  );
};

export default LiveStatusGrid;
