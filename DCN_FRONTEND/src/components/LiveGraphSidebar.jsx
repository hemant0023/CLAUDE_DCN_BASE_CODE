import React, { useState, useEffect } from 'react';
import { 
    Box, 
    Typography, 
    Checkbox, 
    FormControlLabel, 
    Accordion, 
    AccordionSummary, 
    AccordionDetails,
    List,
    ListItem,
    IconButton,
    Tooltip,
    Divider,
    Button
} from '@mui/material';
import { BASE_URL } from "../config";
import { 
    ChevronDown, 
    Cpu, 
    Activity, 
    CheckSquare, 
    Square,
    Filter,
    LayoutDashboard,
    Package
} from 'lucide-react';

const COLORS = [
  '#f97316', '#3b82f6', '#10b981', '#8b5cf6', 
  '#f59e0b', '#6366f1', '#ec4899', '#14b8a6', 
  '#ef4444', '#84cc16', '#06b6d4', '#d946ef'
];

const LiveGraphSidebar = ({ 
    devices, 
    availableSlaves, 
    currentData, 
    selectedSlaves, 
    setSelectedSlaves, 
    selectedParams, 
    setSelectedParams,
    paramColors = {},
    setParamColors = null,
    dcnName = "",
    showParameters = true
}) => {
    const [dcnExpanded, setDcnExpanded] = useState(true);

    const isSelectable = (slaveKey) => {
        const state = currentData[slaveKey]?.DEVICE_BATCH_STATE;
        // For graphing, we allow everything except DEVICE_ERROR
        return state !== 'DEVICE_ERROR';
    };

    const handleSlaveToggle = (slaveKey) => {
        if (!isSelectable(slaveKey)) return;
        
        if (selectedSlaves.includes(slaveKey)) {
            setSelectedSlaves(prev => prev.filter(s => s !== slaveKey));
        } else {
            setSelectedSlaves(prev => [...prev, slaveKey]);
            // Auto-select first few params if none selected and showParameters is enabled
            if (showParameters && (!selectedParams[slaveKey] || selectedParams[slaveKey].length === 0)) {
                const availableParams = getAvailableParams(slaveKey);
                if (availableParams.length > 0) {
                    setSelectedParams(prev => ({
                        ...prev,
                        [slaveKey]: availableParams.slice(0, 4).map(p => p.key)
                    }));
                }
            }
        }
    };

    const handleParamToggle = (slaveKey, paramKey) => {
        const slaveData = currentData[slaveKey];
        if (!slaveData) return;

        // Prevent toggling if data is invalid (NaN)
        const value = slaveData[paramKey];
        if (value === undefined || (typeof value === 'number' && isNaN(value))) return;

        const currentSlaveParams = selectedParams[slaveKey] || [];
        if (currentSlaveParams.includes(paramKey)) {
            setSelectedParams(prev => ({
                ...prev,
                [slaveKey]: currentSlaveParams.filter(p => p !== paramKey)
            }));
        } else {
            setSelectedParams(prev => ({
                ...prev,
                [slaveKey]: [...currentSlaveParams, paramKey]
            }));
        }
    };

    const handleSelectAllParams = (slaveKey) => {
        const allParams = getAvailableParams(slaveKey).map(p => p.key);
        setSelectedParams(prev => ({
            ...prev,
            [slaveKey]: allParams
        }));
    };

    const getAvailableParams = (slaveKey) => {
        const slaveData = currentData[slaveKey];
        if (!slaveData) return [];

        return Object.keys(slaveData)
            .filter(key => key.includes('_PARA_') && !key.endsWith('_label'))
            .map(key => ({
                key,
                label: slaveData[`${key}_label`] || key
            }));
    };

    // Auto-unselect invalid parameters (NaN)
    useEffect(() => {
        Object.keys(selectedParams).forEach(slaveKey => {
            const currentSelected = selectedParams[slaveKey] || [];
            const slaveData = currentData[slaveKey];
            
            if (slaveData && currentSelected.length > 0) {
                const invalidParams = currentSelected.filter(paramKey => {
                    const value = slaveData[paramKey];
                    return value === undefined || (typeof value === 'number' && isNaN(value));
                });

                if (invalidParams.length > 0) {
                    setSelectedParams(prev => ({
                        ...prev,
                        [slaveKey]: (prev[slaveKey] || []).filter(p => !invalidParams.includes(p))
                    }));
                }
            }
        });
    }, [currentData, selectedParams, setSelectedParams]);

    const renderSlaveList = () => (
        <Box sx={{ p: 1 }}>
            {devices.map((device, index) => {
                const slaveKey = `SLAVE_${index + 1}`;
                const isAvailable = availableSlaves.includes(slaveKey);
                const isSelected = selectedSlaves.includes(slaveKey);
                const canBeSelected = isSelectable(slaveKey);
                const params = getAvailableParams(slaveKey);
                const status = currentData[slaveKey]?.DEVICE_BATCH_STATE || 'OFFLINE';

                return (
                    <Accordion 
                        key={slaveKey} 
                        disabled={!isAvailable}
                        expanded={isSelected && isAvailable}
                        sx={{ 
                            mb: 1, 
                            border: '1px solid #f3f4f6', 
                            boxShadow: 'none',
                            '&:before': { display: 'none' },
                            opacity: (isAvailable && canBeSelected) ? 1 : 0.5
                        }}
                    >
                        <AccordionSummary 
                            expandIcon={<ChevronDown size={18} />}
                            sx={{ 
                                minHeight: 48, 
                                '&.Mui-expanded': { minHeight: 48 },
                                bgcolor: isSelected ? 'rgba(249, 115, 22, 0.05)' : 'transparent',
                                cursor: canBeSelected ? 'pointer' : 'not-allowed'
                            }}
                        >
                            <FormControlLabel
                                control={
                                    <Checkbox 
                                        size="small"
                                        checked={isSelected}
                                        disabled={!canBeSelected}
                                        onChange={(e) => {
                                            e.stopPropagation();
                                            canBeSelected && handleSlaveToggle(slaveKey);
                                        }}
                                        onClick={(e) => e.stopPropagation()}
                                        sx={{ color: '#d1d5db', '&.Mui-checked': { color: '#f97316' } }}
                                    />
                                }
                                label={
                                    <Box sx={{ display: 'flex', flexDirection: 'column' }}>
                                        <Box sx={{ display: 'flex', alignItems: 'center', gap: 1 }}>
                                            <Cpu size={16} color={isSelected ? "#f97316" : "#9ca3af"} />
                                            <Typography variant="body2" sx={{ fontWeight: isSelected ? 'bold' : 'medium', color: isSelected ? '#111827' : '#4b5563' }}>
                                                {device.name || `Device ${index + 1}`}
                                            </Typography>
                                        </Box>
                                        {status && (
                                            <Typography variant="caption" sx={{ ml: 3, fontSize: '0.65rem', color: '#6b7280' }}>
                                                {status}
                                            </Typography>
                                        )}
                                    </Box>
                                }
                                sx={{ margin: 0 }}
                            />
                        </AccordionSummary>
                        <AccordionDetails sx={{ p: 0, bgcolor: '#f9fafb' }}>
                            <Box sx={{ px: 2, py: 1, display: 'flex', justifyContent: 'space-between', alignItems: 'center' }}>
                                <Typography variant="caption" sx={{ fontWeight: 'bold', color: '#9ca3af', textTransform: 'uppercase' }}>
                                    Parameters
                                </Typography>
                                <Typography 
                                    variant="caption" 
                                    sx={{ 
                                        color: '#f97316', 
                                        cursor: 'pointer', 
                                        '&:hover': { textDecoration: 'underline' } 
                                    }}
                                    onClick={() => handleSelectAllParams(slaveKey)}
                                >
                                    Select All
                                </Typography>
                            </Box>
                            <List sx={{ py: 0 }}>
                                {params.map((param, idx) => {
                                    const value = currentData[slaveKey]?.[param.key];
                                    const isInvalid = value === undefined || (typeof value === 'number' && isNaN(value));
                                    
                                    return (
                                        <Tooltip 
                                            key={param.key} 
                                            title={isInvalid ? "Invalid Data / Parameter Off" : ""} 
                                            placement="right"
                                            arrow
                                        >
                                            <ListItem 
                                                sx={{ 
                                                    py: 0.5, 
                                                    cursor: isInvalid ? 'not-allowed' : 'pointer',
                                                    display: 'flex',
                                                    alignItems: 'center',
                                                    opacity: isInvalid ? 0.5 : 1,
                                                    '&:hover': { bgcolor: isInvalid ? 'transparent' : 'rgba(249, 115, 22, 0.05)' }
                                                }}
                                                onClick={() => !isInvalid && handleParamToggle(slaveKey, param.key)}
                                            >
                                                <Checkbox 
                                                    size="small"
                                                    disabled={isInvalid}
                                                    checked={(selectedParams[slaveKey] || []).includes(param.key)}
                                                    sx={{ color: '#d1d5db', '&.Mui-checked': { color: '#f97316' }, p: 0.5 }}
                                                />
                                                <Typography variant="caption" sx={{ color: '#4b5563', fontSize: '0.7rem', fontWeight: 'bold', flexGrow: 1 }}>
                                                    {param.label} {isInvalid && "(Off)"}
                                                </Typography>
                                                <input 
                                                    type="color" 
                                                    value={paramColors[param.key] || COLORS[idx % COLORS.length]}
                                                    disabled={isInvalid}
                                                    onClick={(e) => e.stopPropagation()}
                                                    onChange={(e) => {
                                                        e.stopPropagation();
                                                        if (setParamColors) {
                                                            setParamColors(prev => ({ ...prev, [param.key]: e.target.value }));
                                                        }
                                                    }}
                                                    style={{
                                                        border: 'none',
                                                        padding: 0,
                                                        width: 16,
                                                        height: 16,
                                                        borderRadius: '50%',
                                                        cursor: isInvalid ? 'default' : 'pointer',
                                                        backgroundColor: 'transparent',
                                                        overflow: 'hidden',
                                                        opacity: isInvalid ? 0.5 : 1
                                                    }}
                                                />
                                            </ListItem>
                                        </Tooltip>
                                    );
                                })}
                                {params.length === 0 && (
                                    <ListItem>
                                        <Typography variant="caption" sx={{ color: '#9ca3af', fontStyle: 'italic' }}>
                                            No parameters found
                                        </Typography>
                                    </ListItem>
                                )}
                            </List>
                        </AccordionDetails>
                    </Accordion>
                );
            })}
        </Box>
    );

    return (
        <Box sx={{ 
            width: 300, 
            minWidth: 300,
            flexShrink: 0,
            height: '100%', 
            bgcolor: '#fff', 
            borderRight: '1px solid #e5e7eb',
            display: 'flex',
            flexDirection: 'column',
            overflow: 'hidden',
            zIndex: 10
        }}>
            <Box sx={{ p: 2, borderBottom: '1px solid #e5e7eb', display: 'flex', alignItems: 'center', justifyContent: 'space-between' }}>
                <Box sx={{ display: 'flex', alignItems: 'center', gap: 1 }}>
                    <Typography variant="subtitle1" sx={{ fontWeight: 'bold', color: '#111827', textTransform: 'uppercase', letterSpacing: 0.5 }}>
                        DCN DEVICES
                    </Typography>

                </Box>
                {dcnName && (
                    <Button
                        variant="contained"
                        size="small"
                        onClick={async () => {
                            try {
                                await fetch(`${BASE_URL}/HOOTER_FEEDBACK`, {
                                    method: 'POST',
                                    headers: { 'Content-Type': 'application/json' },
                                    body: JSON.stringify({
                                        [dcnName]: {
                                            HOOTER_FEEDBACK: "OFF"
                                        }
                                    })
                                });
                            } catch (error) {
                                console.error('Failed to send hooter feedback:', error);
                            }
                        }}
                        sx={{
                            bgcolor: '#ef4444',
                            color: 'white',
                            fontWeight: 'bold',
                            fontSize: '0.7rem',
                            minWidth: 'auto',
                            py: 0.5,
                            px: 1.5,
                            '&:hover': { bgcolor: '#dc2626' },
                            boxShadow: 'none'
                        }}
                    >
                        HOOTER
                    </Button>
                )}
            </Box>

            <Box sx={{ flexGrow: 1, overflowY: 'auto' }}>
                {dcnName ? (
                    <Accordion defaultExpanded sx={{ boxShadow: 'none', '&:before': { display: 'none' } }}>
                        <AccordionSummary 
                            expandIcon={<ChevronDown size={18} />}
                            sx={{ borderBottom: '1px solid #f3f4f6', bgcolor: '#f9fafb' }}
                        >
                            <Box sx={{ display: 'flex', alignItems: 'center', gap: 1 }}>
                                <Package size={18} color="#f97316" />
                                <Typography variant="subtitle2" sx={{ fontWeight: 'bold', color: '#374151' }}>
                                    {dcnName}
                                </Typography>
                            </Box>
                        </AccordionSummary>
                        <AccordionDetails sx={{ p: 0 }}>
                            {renderSlaveList()}
                        </AccordionDetails>
                    </Accordion>
                ) : (
                    renderSlaveList()
                )}

                {devices.length === 0 && (
                    <Box sx={{ p: 4, textAlign: 'center' }}>
                        <Typography variant="body2" color="textSecondary">
                            No devices configured.
                        </Typography>
                    </Box>
                ) }
            </Box>
            
            <Box sx={{ p: 2, borderTop: '1px solid #e5e7eb', bgcolor: '#f9fafb', display: 'flex', flexDirection: 'column', gap: 2 }}>
                <Typography variant="caption" sx={{ color: '#6b7280', display: 'flex', alignItems: 'center', gap: 1 }}>
                    <Activity size={14} /> Live Status: {availableSlaves.length} connected
                </Typography>
            </Box>
        </Box>
    );
};

export default LiveGraphSidebar;
