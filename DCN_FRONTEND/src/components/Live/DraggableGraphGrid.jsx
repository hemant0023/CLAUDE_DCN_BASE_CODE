import React, { useState } from 'react';
import { Box } from '@mui/material';
import LiveStatusGrid from './LiveStatusGrid';

const DraggableGraphGrid = ({ items, onReorder, renderItem }) => {
  const [draggedIndex, setDraggedIndex] = useState(null);
  const [dragOverIndex, setDragOverIndex] = useState(null);

  const handleDragStart = (e, index) => {
    setDraggedIndex(index);
    e.dataTransfer.setData('sourceIndex', index);
    e.dataTransfer.effectAllowed = 'move';
    setTimeout(() => {
      if (e.target) e.target.style.opacity = '0.4';
    }, 0);
  };

  const handleDragEnd = (e) => {
    setDraggedIndex(null);
    setDragOverIndex(null);
    e.currentTarget.style.opacity = '1';
  };

  const handleDragOver = (e, index) => {
    e.preventDefault();
    if (dragOverIndex !== index) {
      setDragOverIndex(index);
    }
    return false;
  };

  const handleDrop = (e, targetIndex) => {
    e.preventDefault();
    const sourceIndex = parseInt(e.dataTransfer.getData('sourceIndex'));
    setDraggedIndex(null);
    setDragOverIndex(null);
    
    if (sourceIndex === targetIndex || isNaN(sourceIndex)) return;
    onReorder(sourceIndex, targetIndex);
  };

  return (
    <LiveStatusGrid>
      {items.map((item, idx) => (
        <Box
          key={item.key || idx}
          onDragOver={(e) => handleDragOver(e, idx)}
          onDrop={(e) => handleDrop(e, idx)}
          sx={{
            position: 'relative',
            '&::after': dragOverIndex === idx && draggedIndex !== idx ? {
              content: '""',
              position: 'absolute',
              top: 0,
              bottom: 0,
              left: -4,
              width: 4,
              backgroundColor: '#f97316',
              borderRadius: 2,
              animation: 'pulse 1.5s infinite'
            } : {}
          }}
        >
          {renderItem(item, idx, {
            draggable: true,
            onDragStart: (e) => handleDragStart(e, idx),
            onDragEnd: handleDragEnd,
            sx: {
              border: dragOverIndex === idx ? '2px solid #f97316' : '1px solid #e5e7eb',
              transform: draggedIndex === idx ? 'scale(0.95)' : 'none',
              boxShadow: dragOverIndex === idx ? '0 8px 30px rgba(249, 115, 22, 0.15)' : 'none',
            }
          })}
        </Box>
      ))}
    </LiveStatusGrid>
  );
};

export default DraggableGraphGrid;
