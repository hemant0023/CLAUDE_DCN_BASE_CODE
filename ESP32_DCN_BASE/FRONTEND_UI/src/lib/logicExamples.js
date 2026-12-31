// Control templates for a new logic program, after usual industrial practice. The terminals are a proposal and can be changed.
// An input contact connects its terminal to ground. INVERT: TRUE while it is closed. Stop, trip and dry run are normally closed (NC)
// contacts without INVERT, so they are TRUE while open: a broken wire stops the machine too (fail-safe).
const no = (TAG) => ({ TYPE: "NO", TAG });
const nc = (TAG) => ({ TYPE: "NC", TAG });
const rise = (TAG) => ({ TYPE: "RISE", TAG });
const lost = (TAG) => ({ TYPE: "LOST", TAG });
const cmp = (TYPE, TAG, VALUE) => ({ TYPE, TAG, VALUE });
const coil = (TAG) => ({ TYPE: "COIL", TAG });
const set = (TAG) => ({ TYPE: "SET", TAG });
const reset = (TAG) => ({ TYPE: "RESET", TAG });
const ton = (TAG, VALUE) => ({ TYPE: "TON", TAG, VALUE });
const move = (TAG, VALUE) => ({ TYPE: "MOVE", TAG, VALUE });
const fb = (TYPE, TAG, p) => ({ TYPE, TAG, ...p });
const hours = (TAG) => fb("INTEGRAL", TAG, { IN: 1, PER_S: 3600 });
// Tags
const push = (NAME, PIN, LABEL) => ({ NAME, KIND: "INPUT", PIN, LABEL, INVERT: true }); // contact that closes
const safe = (NAME, PIN, LABEL) => ({ NAME, KIND: "INPUT", PIN, LABEL }); // contact that opens
const out = (NAME, PIN, LABEL, ...INTERLOCK) => ({ NAME, KIND: "OUTPUT", PIN, LABEL, ...(INTERLOCK.length && { INTERLOCK }) });
const flag = (NAME, LABEL, more) => ({ NAME, KIND: "BIT", LABEL, ...more });
const button = (NAME, LABEL) => flag(NAME, LABEL, { WRITE: true, PULSE: true });
const timer = (NAME, LABEL) => ({ NAME, KIND: "TIMER", LABEL });
const param = (NAME, LABEL, START, MIN, MAX, UNIT, DECIMALS) => ({ NAME, KIND: "NUMBER", LABEL, START, MIN, MAX, WRITE: true, KEEP: true, ...(UNIT && { UNIT }), ...(DECIMALS && { DECIMALS }) });
const result = (NAME, LABEL, UNIT, DECIMALS, more) => ({ NAME, KIND: "NUMBER", LABEL, UNIT, DECIMALS, ...more });
const runHours = (NAME, LABEL) => result(NAME, LABEL, "h", 1, { KEEP: true });
const ai = (NAME, CHANNEL, LABEL, UNIT, FROM, TO, DECIMALS) => ({ NAME, KIND: "ADC", CHANNEL, LABEL, UNIT, DECIMALS, MV_FROM: 600, MV_TO: 3000, FROM, TO }); // 4 to 20 mA on 150 ohm
const ao = (NAME, CHANNEL, LABEL) => ({ NAME, KIND: "DAC", CHANNEL, LABEL, UNIT: "%", DECIMALS: 1, MV_FROM: 0, MV_TO: 2048, FROM: 0, TO: 100 });

/** GROUP: the heading in the choice. TEXT: how it controls, for the person who chooses. */
export const EXAMPLES = [
  {
    ID: "MOTOR_DOL", GROUP: "Motor control", NAME: "Direct-on-line (DOL) starter", NOTE: "DOL motor starter with seal-in, overload trip, run feedback monitoring and hour meter",
    TEXT: "START latches the contactor through its seal-in contact. STOP, thermal overload or missing run feedback (2 s) trips it. A trip stays latched until RESET. The motor does not restart by itself after a power failure.",
    LOGIC: {
      CYCLE_MS: 50,
      TAGS: [
        push("START", "C1", "Start push button (NO)"), safe("STOP", "C2", "Stop push button (NC)"), safe("OVERLOAD", "C3", "Thermal overload relay (NC)"), push("RUN_FB", "C4", "Contactor feedback (NO)"),
        out("MOTOR", "C5", "Motor contactor"), out("TRIP_LAMP", "C6", "Trip indication lamp"),
        button("RESET", "Trip reset"), flag("TRIP", "Motor tripped", { KEEP: true }), timer("T_FEEDBACK", "Feedback monitoring time"), runHours("RUN_HOURS", "Motor running hours"),
      ],
      RUNGS: [
        { NOTE: "Contactor feedback monitoring", IN: [[[no("MOTOR"), nc("RUN_FB")]]], OUT: [ton("T_FEEDBACK", 2)] },
        { NOTE: "Trip reset, only after the cause is cleared", IN: [[[no("RESET"), nc("OVERLOAD")]]], OUT: [reset("TRIP")] },
        { NOTE: "Trip latch: overload or feedback failure", IN: [[[no("OVERLOAD")], [no("T_FEEDBACK")]]], OUT: [set("TRIP")] },
        { NOTE: "Motor contactor with seal-in", IN: [[[no("START")], [no("MOTOR")]], [[nc("STOP"), nc("TRIP")]]], OUT: [coil("MOTOR")] },
        { NOTE: "Trip indication", IN: [[[no("TRIP")]]], OUT: [coil("TRIP_LAMP")] },
        { NOTE: "Hour meter", IN: [[[no("RUN_FB")]]], OUT: [hours("RUN_HOURS")] },
      ],
    },
  },
  {
    ID: "STAR_DELTA", GROUP: "Motor control", NAME: "Star-delta starter", NOTE: "Star-delta motor starter with adjustable star time and changeover pause. Contactors are interlocked",
    TEXT: "Main and star contactors close first. After the star time the star contactor opens, and after a pause of 0.1 s the delta contactor closes. Star and delta are interlocked. Fit the electrical interlock of the contactors as well.",
    LOGIC: {
      CYCLE_MS: 20,
      TAGS: [
        push("START", "C1", "Start push button (NO)"), safe("STOP", "C2", "Stop push button (NC)"), safe("OVERLOAD", "C3", "Thermal overload relay (NC)"),
        out("K_MAIN", "C5", "Main contactor"), out("K_STAR", "C6", "Star contactor", "K_DELTA"), out("K_DELTA", "C7", "Delta contactor", "K_STAR"),
        param("STAR_TIME", "Star time", 8, 1, 60, "s"), timer("T_STAR", "Time in star"), timer("T_PAUSE", "Changeover pause"),
      ],
      RUNGS: [
        { NOTE: "Main contactor with seal-in", IN: [[[no("START")], [no("K_MAIN")]], [[nc("STOP"), nc("OVERLOAD")]]], OUT: [coil("K_MAIN"), ton("T_STAR", "STAR_TIME")] },
        { NOTE: "Star contactor during run-up", IN: [[[no("K_MAIN"), nc("T_STAR"), nc("K_DELTA")]]], OUT: [coil("K_STAR")] },
        { NOTE: "Open transition pause", IN: [[[no("T_STAR"), nc("K_STAR")]]], OUT: [ton("T_PAUSE", 0.1)] },
        { NOTE: "Delta contactor", IN: [[[no("K_MAIN"), no("T_PAUSE")]]], OUT: [coil("K_DELTA")] },
      ],
    },
  },
  {
    ID: "FWD_REV", GROUP: "Motor control", NAME: "Forward-reverse starter", NOTE: "Reversing starter. Changing direction needs a stop and the reversal pause",
    TEXT: "Each direction has a seal-in contact. The opposite direction is blocked while the motor runs and for 1 s after it stops. Both contactors are interlocked.",
    LOGIC: {
      CYCLE_MS: 50,
      TAGS: [
        push("START_FWD", "C1", "Start forward (NO)"), push("START_REV", "C2", "Start reverse (NO)"), safe("STOP", "C3", "Stop push button (NC)"), safe("OVERLOAD", "C4", "Thermal overload relay (NC)"),
        out("K_FWD", "C5", "Forward contactor", "K_REV"), out("K_REV", "C6", "Reverse contactor", "K_FWD"),
        param("REV_PAUSE", "Reversal pause", 1, 0.1, 60, "s", 1), timer("T_FWD", "Block after forward"), timer("T_REV", "Block after reverse"),
      ],
      RUNGS: [
        { NOTE: "Forward contactor", IN: [[[no("START_FWD")], [no("K_FWD")]], [[nc("T_REV"), nc("STOP"), nc("OVERLOAD")]]], OUT: [coil("K_FWD")] },
        { NOTE: "Reverse is blocked while forward runs, and for the pause", IN: [[[no("K_FWD")]]], OUT: [{ TYPE: "TOF", TAG: "T_FWD", VALUE: "REV_PAUSE" }] },
        { NOTE: "Reverse contactor", IN: [[[no("START_REV")], [no("K_REV")]], [[nc("T_FWD"), nc("STOP"), nc("OVERLOAD")]]], OUT: [coil("K_REV")] },
        { NOTE: "Forward is blocked while reverse runs, and for the pause", IN: [[[no("K_REV")]]], OUT: [{ TYPE: "TOF", TAG: "T_REV", VALUE: "REV_PAUSE" }] },
      ],
    },
  },
  {
    ID: "VFD_SPEED", GROUP: "Motor control", NAME: "VFD speed reference with ramp", NOTE: "Run command and analog speed reference for a variable frequency drive, with acceleration and deceleration ramp",
    TEXT: "RUN_CMD starts the drive. The speed reference follows the setpoint with the set acceleration and deceleration. On stop the reference ramps down to 0 before the run contact opens. A drive fault stops it at once and stays latched until RESET.",
    LOGIC: {
      CYCLE_MS: 100,
      TAGS: [
        flag("RUN_CMD", "Run command", { WRITE: true }), safe("VFD_FAULT", "C1", "Drive fault contact (NC)"), button("RESET", "Fault reset"),
        param("SPEED_SP", "Speed setpoint", 50, 0, 100, "%"), param("ACCEL", "Acceleration", 10, 0.1, 100, "%/s", 1), param("DECEL", "Deceleration", 10, 0.1, 100, "%/s", 1),
        result("TARGET", "Reference target", "%", 1), ao("SPEED_REF", 1, "Speed reference to the VFD"), out("VFD_RUN", "C5", "Run contact to the VFD"), flag("FAULT", "Drive fault latched", { KEEP: true }),
      ],
      RUNGS: [
        { NOTE: "Fault reset", IN: [[[no("RESET"), nc("VFD_FAULT")]]], OUT: [reset("FAULT")] },
        { NOTE: "Fault latch, cancels the run command", IN: [[[no("VFD_FAULT")]]], OUT: [set("FAULT"), reset("RUN_CMD")] },
        { NOTE: "Target while running", IN: [[[no("RUN_CMD"), nc("FAULT")]]], OUT: [move("TARGET", "SPEED_SP")] },
        { NOTE: "Target 0 for a controlled stop", IN: [[[nc("RUN_CMD")], [no("FAULT")]]], OUT: [move("TARGET", 0)] },
        { NOTE: "Acceleration and deceleration ramp", OUT: [fb("RAMP", "SPEED_REF", { IN: "TARGET", UP: "ACCEL", DOWN: "DECEL" })] },
        { NOTE: "Reference to 0 at once on a fault", IN: [[[no("FAULT")]]], OUT: [move("SPEED_REF", 0)] },
        { NOTE: "Run contact until the ramp is at 0", IN: [[[no("RUN_CMD")], [cmp("GT", "SPEED_REF", 0.5)]], [[nc("FAULT")]]], OUT: [coil("VFD_RUN")] },
      ],
    },
  },
  {
    ID: "DUTY_STANDBY", GROUP: "Pumps and level", NAME: "Duty-standby pump changeover", NOTE: "Two pumps, one duty and one standby. Alternation at each stop, automatic changeover without flow",
    TEXT: "One pump runs on demand. At the end of each demand the duty changes, so both pumps get equal running hours. Without flow for 10 s the pump is taken out of service, its fault is latched, and the standby pump takes over.",
    LOGIC: {
      CYCLE_MS: 100,
      TAGS: [
        push("DEMAND", "C1", "Pump demand contact (NO)"), push("FLOW", "C2", "Flow switch (NO)"), button("RESET", "Pump fault reset"),
        out("PUMP_1", "C5", "Pump 1 contactor", "PUMP_2"), out("PUMP_2", "C6", "Pump 2 contactor", "PUMP_1"), out("ALARM", "C7", "Common pump alarm"),
        result("DUTY", "Duty pump number", "", 0, { START: 1, MIN: 1, MAX: 2, KEEP: true }), param("FLOW_TIME", "Flow monitoring time", 10, 1, 300, "s"),
        timer("T_FLOW_1", "Pump 1 without flow"), timer("T_FLOW_2", "Pump 2 without flow"), flag("FAULT_1", "Pump 1 out of service", { KEEP: true }), flag("FAULT_2", "Pump 2 out of service", { KEEP: true }),
        runHours("HOURS_1", "Pump 1 running hours"), runHours("HOURS_2", "Pump 2 running hours"),
      ],
      RUNGS: [
        { NOTE: "Duty alternation at the end of each demand", IN: [[[{ TYPE: "FALL", TAG: "DEMAND" }]]], OUT: [move("DUTY", "3-DUTY")] },
        { NOTE: "Fault reset", IN: [[[no("RESET")]]], OUT: [reset("FAULT_1"), reset("FAULT_2")] },
        { NOTE: "Pump 1 flow monitoring", IN: [[[no("PUMP_1"), nc("FLOW")]]], OUT: [ton("T_FLOW_1", "FLOW_TIME")] },
        { NOTE: "Pump 2 flow monitoring", IN: [[[no("PUMP_2"), nc("FLOW")]]], OUT: [ton("T_FLOW_2", "FLOW_TIME")] },
        { NOTE: "Pump 1 out of service", IN: [[[no("T_FLOW_1")]]], OUT: [set("FAULT_1")] },
        { NOTE: "Pump 2 out of service", IN: [[[no("T_FLOW_2")]]], OUT: [set("FAULT_2")] },
        { NOTE: "Pump 1: on duty, or pump 2 is out of service", IN: [[[no("DEMAND"), nc("FAULT_1")]], [[cmp("EQ", "DUTY", 1)], [no("FAULT_2")]]], OUT: [coil("PUMP_1")] },
        { NOTE: "Pump 2: on duty, or pump 1 is out of service", IN: [[[no("DEMAND"), nc("FAULT_2")]], [[cmp("EQ", "DUTY", 2)], [no("FAULT_1")]]], OUT: [coil("PUMP_2")] },
        { NOTE: "Common alarm", IN: [[[no("FAULT_1")], [no("FAULT_2")]]], OUT: [coil("ALARM")] },
        { NOTE: "Hour meter pump 1", IN: [[[no("PUMP_1")]]], OUT: [hours("HOURS_1")] },
        { NOTE: "Hour meter pump 2", IN: [[[no("PUMP_2")]]], OUT: [hours("HOURS_2")] },
      ],
    },
  },
  {
    ID: "TANK_LEVEL", GROUP: "Pumps and level", NAME: "Tank level control", NOTE: "Two-point level control with auto and manual mode, dry run protection and high-high level cut-off",
    TEXT: "The filling pump starts at the low level and stops at the high level. Manual mode runs it by hand. Dry run, high-high level or a failed level transmitter (4 to 20 mA) stops it in both modes and gives an alarm.",
    LOGIC: {
      CYCLE_MS: 200,
      TAGS: [
        ai("LEVEL", 1, "Tank level transmitter", "%", 0, 100, 1), safe("DRY_RUN", "C1", "Dry run protection (NC)"), flag("AUTO", "Automatic mode", { WRITE: true, KEEP: true, START: 1 }), flag("MANUAL_RUN", "Manual run command", { WRITE: true }),
        param("LOW", "Pump start level", 30, 0, 100, "%"), param("HIGH", "Pump stop level", 90, 0, 100, "%"), param("HIGH_HIGH", "High-high level limit", 95, 0, 110, "%"),
        flag("LEVEL_FAIL", "Level transmitter failure"), flag("DEMAND", "Filling demand"), timer("T_HH", "High-high level delay"),
        out("PUMP", "C5", "Filling pump contactor"), out("ALARM", "C6", "Level or dry run alarm"),
      ],
      RUNGS: [
        { NOTE: "Transmitter failure, wire break", IN: [[[lost("LEVEL")]]], OUT: [coil("LEVEL_FAIL")] },
        { NOTE: "Two-point level control", OUT: [fb("HYSTERESIS", "DEMAND", { IN: "LEVEL", ON_AT: "LOW", OFF_AT: "HIGH" })] },
        { NOTE: "High-high level, delayed against waves", IN: [[[cmp("GE", "LEVEL", "HIGH_HIGH")]]], OUT: [ton("T_HH", 2)] },
        { NOTE: "Filling pump, auto or manual, with protections", IN: [[[no("AUTO"), no("DEMAND")], [nc("AUTO"), no("MANUAL_RUN")]], [[nc("DRY_RUN"), nc("T_HH"), nc("LEVEL_FAIL")]]], OUT: [coil("PUMP")] },
        { NOTE: "Common alarm", IN: [[[no("LEVEL_FAIL")], [no("DRY_RUN")], [no("T_HH")]]], OUT: [coil("ALARM")] },
      ],
    },
  },
  {
    ID: "TEMP_PID", GROUP: "Closed-loop control", NAME: "Temperature PID control", NOTE: "PID temperature loop with PWM output for a solid state relay, auto-manual and over-temperature trip",
    TEXT: "Reverse-acting PID: the heater output rises when the temperature is below the setpoint. Auto-manual changeover is bumpless. Over-temperature latches a trip and a failed transmitter sets the output to 0 %. Fit an independent limiter.",
    LOGIC: {
      CYCLE_MS: 200,
      TAGS: [
        ai("TEMP", 1, "Process temperature (PV)", "°C", 0, 200, 1), { NAME: "HEATER", KIND: "PWM", PIN: "GPIO14", FREQUENCY: 5, LABEL: "Heater output (SSR)", UNIT: "%", DECIMALS: 1 },
        flag("ENABLE", "Control enable", { WRITE: true }), flag("AUTO", "Automatic mode", { WRITE: true, KEEP: true, START: 1 }), param("MAN_OUT", "Manual output", 0, 0, 100, "%"),
        param("SP", "Temperature setpoint (SP)", 80, 0, 180, "°C", 1), param("KP", "Proportional gain (KP)", 5, 0.01, 1000, "", 2), param("TI", "Integral time (TI)", 120, 0, 36000, "s"), param("TD", "Derivative time (TD)", 20, 0, 3600, "s"),
        param("TEMP_MAX", "Over-temperature limit", 190, 0, 200, "°C"), button("RESET", "Trip reset"), flag("TRIP", "Over-temperature trip", { KEEP: true }), out("ALARM", "C5", "Temperature alarm"),
      ],
      RUNGS: [
        { NOTE: "Trip reset below the limit", IN: [[[no("RESET"), cmp("LT", "TEMP", "TEMP_MAX")]]], OUT: [reset("TRIP")] },
        { NOTE: "Over-temperature trip", IN: [[[cmp("GE", "TEMP", "TEMP_MAX")]]], OUT: [set("TRIP")] },
        { NOTE: "PID temperature controller", IN: [[[no("ENABLE"), nc("TRIP")]]], OUT: [fb("PID", "HEATER", { PV: "TEMP", SP: "SP", KP: "KP", TI: "TI", TD: "TD", OUT_MIN: 0, OUT_MAX: 100, AUTO: "AUTO", MAN: "MAN_OUT" })] },
        { NOTE: "Alarm: trip or transmitter failure", IN: [[[no("TRIP")], [lost("TEMP")]]], OUT: [coil("ALARM")] },
      ],
    },
  },
  {
    ID: "PRESSURE_PID", GROUP: "Closed-loop control", NAME: "Constant pressure with VFD", NOTE: "Constant pressure booster: PID on the pressure transmitter gives the speed reference of the pump drive, with sleep mode",
    TEXT: "The PID keeps the pressure at the setpoint by the pump speed. At minimum speed for 30 s with the pressure reached, the pump goes to sleep. It wakes up when the pressure falls below the wake-up limit. A drive fault or failed transmitter stops it.",
    LOGIC: {
      CYCLE_MS: 100,
      TAGS: [
        ai("PRESSURE", 1, "Discharge pressure (PV)", "bar", 0, 10, 2), safe("VFD_FAULT", "C1", "Drive fault contact (NC)"), safe("DRY_RUN", "C2", "Dry run protection (NC)"), flag("ENABLE", "System enable", { WRITE: true, KEEP: true }),
        param("SP", "Pressure setpoint (SP)", 4, 0, 10, "bar", 2), param("WAKE", "Wake-up pressure", 3.5, 0, 10, "bar", 2), param("KP", "Proportional gain (KP)", 8, 0.01, 1000, "", 2), param("TI", "Integral time (TI)", 5, 0, 3600, "s", 1), param("SPEED_MIN", "Minimum speed", 30, 0, 90, "%"),
        ao("SPEED_REF", 1, "Speed reference to the VFD"), out("VFD_RUN", "C5", "Run contact to the VFD"), out("ALARM", "C6", "Pump alarm"),
        flag("STOP_CAUSE", "Fault, dry run or no signal"), flag("SLEEP", "Sleep mode"), timer("T_SLEEP", "Time at minimum speed"), runHours("RUN_HOURS", "Pump running hours"),
      ],
      RUNGS: [
        { NOTE: "Conditions that stop the pump", IN: [[[no("VFD_FAULT")], [no("DRY_RUN")], [lost("PRESSURE")]]], OUT: [coil("STOP_CAUSE"), coil("ALARM")] },
        { NOTE: "Minimum speed and pressure reached", IN: [[[no("VFD_RUN"), cmp("LE", "SPEED_REF", "SPEED_MIN+1"), cmp("GE", "PRESSURE", "SP")]]], OUT: [ton("T_SLEEP", 30)] },
        { NOTE: "Go to sleep", IN: [[[no("T_SLEEP")]]], OUT: [set("SLEEP")] },
        { NOTE: "Wake up", IN: [[[cmp("LT", "PRESSURE", "WAKE")], [nc("ENABLE")]]], OUT: [reset("SLEEP")] },
        { NOTE: "Run contact to the drive", IN: [[[no("ENABLE"), nc("SLEEP"), nc("STOP_CAUSE")]]], OUT: [coil("VFD_RUN")] },
        { NOTE: "PID pressure controller", IN: [[[no("VFD_RUN")]]], OUT: [fb("PID", "SPEED_REF", { PV: "PRESSURE", SP: "SP", KP: "KP", TI: "TI", OUT_MIN: "SPEED_MIN", OUT_MAX: 100 }), hours("RUN_HOURS")] },
      ],
    },
  },
  {
    ID: "FAN_SPEED", GROUP: "Closed-loop control", NAME: "Fan speed by temperature", NOTE: "Proportional fan speed from the temperature of a Modbus slave. Choose the slave in the tag TEMP",
    TEXT: "The fan speed follows the temperature in a straight line: 20 % at the start temperature, 100 % at the full speed temperature. If the sensor does not answer, the fan runs at full speed (fail-safe).",
    LOGIC: {
      CYCLE_MS: 500,
      TAGS: [
        { NAME: "TEMP", KIND: "SLAVE", DEVICE: 1, POINT: "T", LABEL: "Measured temperature", UNIT: "°C", DECIMALS: 1 },
        { NAME: "FAN", KIND: "PWM", PIN: "GPIO14", FREQUENCY: 1000, LABEL: "Fan speed output", UNIT: "%", SAFE: 100 },
        param("T_START", "Fan start temperature", 30, 0, 100, "°C"), param("T_FULL", "Full speed temperature", 50, 0, 100, "°C"), flag("FAN_ON", "Fan demand"),
      ],
      RUNGS: [
        { NOTE: "Fan demand with 2 °C hysteresis", OUT: [fb("HYSTERESIS", "FAN_ON", { IN: "TEMP", ON_AT: "T_START", OFF_AT: "T_START-2" })] },
        { NOTE: "Linear speed characteristic", IN: [[[no("FAN_ON")]]], OUT: [fb("SCALE", "FAN", { IN: "TEMP", IN_MIN: "T_START", IN_MAX: "T_FULL", OUT_MIN: 20, OUT_MAX: 100 })] },
        { NOTE: "No demand: fan off", IN: [[[nc("FAN_ON")]]], OUT: [move("FAN", 0)] },
        { NOTE: "Sensor failure: full speed (fail-safe)", IN: [[[lost("TEMP")]]], OUT: [move("FAN", 100)] },
      ],
    },
  },
  {
    ID: "ALARM_PANEL", GROUP: "Alarm handling", NAME: "Alarm annunciator, 2 points", NOTE: "Annunciator with first a flashing lamp and horn, after acknowledge a steady lamp, after return to normal off",
    TEXT: "A new alarm flashes its lamp and sounds the horn. ACKNOWLEDGE silences the horn and makes the lamp steady. The lamp goes off when the alarm is acknowledged and back to normal, as in the usual annunciator sequence with automatic reset. Copy the rungs for more points.",
    LOGIC: {
      CYCLE_MS: 100,
      TAGS: [
        safe("ALARM_1", "C1", "Alarm contact 1 (NC)"), safe("ALARM_2", "C2", "Alarm contact 2 (NC)"), push("ACK", "C3", "Acknowledge push button (NO)"), push("LAMP_TEST", "C4", "Lamp test push button (NO)"),
        out("LAMP_1", "C5", "Alarm lamp 1"), out("LAMP_2", "C6", "Alarm lamp 2"), out("HORN", "C7", "Horn"), flag("FLASH", "Flasher 1 Hz"),
        flag("ACTIVE_1", "Alarm 1 active"), flag("ACKED_1", "Alarm 1 acknowledged"), flag("ACTIVE_2", "Alarm 2 active"), flag("ACKED_2", "Alarm 2 acknowledged"),
      ],
      RUNGS: [
        { NOTE: "Flasher", OUT: [fb("BLINK", "FLASH", { ON_S: 0.5, OFF_S: 0.5 })] },
        ...[1, 2].flatMap((n) => [
          { NOTE: `Alarm ${n}: latch, short alarms are kept too`, IN: [[[no(`ALARM_${n}`)]]], OUT: [set(`ACTIVE_${n}`)] },
          { NOTE: `Alarm ${n}: acknowledge`, IN: [[[rise("ACK"), no(`ACTIVE_${n}`)]]], OUT: [set(`ACKED_${n}`)] },
          { NOTE: `Alarm ${n}: automatic reset after return to normal`, IN: [[[nc(`ALARM_${n}`), no(`ACKED_${n}`)]]], OUT: [reset(`ACTIVE_${n}`), reset(`ACKED_${n}`)] },
          { NOTE: `Alarm ${n}: lamp flashing, then steady`, IN: [[[no(`ACTIVE_${n}`), no("FLASH")], [no(`ACTIVE_${n}`), no(`ACKED_${n}`)], [no("LAMP_TEST")]]], OUT: [coil(`LAMP_${n}`)] },
        ]),
        { NOTE: "Horn until every alarm is acknowledged", IN: [[[no("ACTIVE_1"), nc("ACKED_1")], [no("ACTIVE_2"), nc("ACKED_2")]]], OUT: [coil("HORN")] },
      ],
    },
  },
  {
    ID: "BATCH_DOSING", GROUP: "Counting and dosing", NAME: "Flow totalizer and batch dosing", NOTE: "Doses a preset quantity from a flow transmitter, with total and overrun correction",
    TEXT: "START resets the batch quantity and opens the valve. The flow is integrated, and the valve closes at the preset quantity minus the overrun correction. STOP or a failed flow transmitter closes it at once. The total quantity is retentive.",
    LOGIC: {
      CYCLE_MS: 50,
      TAGS: [
        ai("FLOW", 1, "Flow transmitter", "L/min", 0, 100, 1), push("START", "C1", "Start batch (NO)"), safe("STOP", "C2", "Stop (NC)"),
        param("PRESET", "Batch preset quantity", 50, 0.1, 100000, "L", 1), param("OVERRUN", "Overrun correction", 0.2, 0, 100, "L", 2),
        result("BATCH", "Batch quantity", "L", 1), result("TOTAL", "Total quantity", "L", 0, { KEEP: true }), out("VALVE", "C5", "Dosing valve"), out("DONE_LAMP", "C6", "Batch complete lamp"),
        flag("FLOW_FAIL", "Flow transmitter failure"),
      ],
      RUNGS: [
        { NOTE: "Transmitter failure", IN: [[[lost("FLOW")]]], OUT: [coil("FLOW_FAIL")] },
        { NOTE: "New batch: quantity to 0", IN: [[[nc("VALVE"), rise("START")]]], OUT: [reset("BATCH")] },
        { NOTE: "Dosing valve with seal-in", IN: [[[no("START")], [no("VALVE")]], [[nc("STOP"), nc("FLOW_FAIL"), cmp("LT", "BATCH", "PRESET-OVERRUN")]]], OUT: [coil("VALVE")] },
        { NOTE: "Totalizers, low flow cut-off 0.5 L/min", IN: [[[cmp("GT", "FLOW", 0.5)]]], OUT: [fb("INTEGRAL", "BATCH", { IN: "FLOW", PER_S: 60 }), fb("INTEGRAL", "TOTAL", { IN: "FLOW", PER_S: 60 })] },
        { NOTE: "Batch complete", IN: [[[cmp("GE", "BATCH", "PRESET-OVERRUN"), nc("VALVE")]]], OUT: [coil("DONE_LAMP")] },
      ],
    },
  },
  {
    ID: "PART_COUNT", GROUP: "Counting and dosing", NAME: "Piece counter with batch stop", NOTE: "Counts pieces on a conveyor and stops it at the preset quantity, with a horn signal",
    TEXT: "Each piece at the sensor counts once. At the preset value the conveyor stops and the horn sounds for 3 s. NEXT_BATCH resets the counter and the conveyor runs again. The count is retentive.",
    LOGIC: {
      CYCLE_MS: 20,
      TAGS: [
        push("PIECE", "C1", "Piece sensor (NO)"), param("PRESET", "Pieces per batch", 100, 1, 100000), button("NEXT_BATCH", "Next batch"), { NAME: "PIECES", KIND: "COUNTER", LABEL: "Piece counter", KEEP: true },
        out("CONVEYOR", "C5", "Conveyor contactor"), out("HORN", "C6", "Horn"), timer("T_HORN", "Horn signal time"),
      ],
      RUNGS: [
        { NOTE: "Count up", IN: [[[no("PIECE")]]], OUT: [{ TYPE: "CTU", TAG: "PIECES", VALUE: "PRESET" }] },
        { NOTE: "Counter reset for the next batch", IN: [[[no("NEXT_BATCH")]]], OUT: [reset("PIECES")] },
        { NOTE: "Conveyor runs until the preset value", IN: [[[nc("PIECES")]]], OUT: [coil("CONVEYOR")] },
        { NOTE: "Horn signal at batch complete", IN: [[[no("PIECES")]]], OUT: [{ TYPE: "TP", TAG: "T_HORN", VALUE: 3 }] },
        { NOTE: "Horn", IN: [[[no("T_HORN")]]], OUT: [coil("HORN")] },
      ],
    },
  },
  {
    ID: "FILL_MIX_DRAIN", GROUP: "Sequence control", NAME: "Fill, mix and drain sequence", NOTE: "Step sequence with transitions, step number and step time monitoring",
    TEXT: "Step 0 idle, step 1 fill until the high level, step 2 mix for the set time, step 3 drain until the low level, then idle. A step that takes too long, or STOP, ends the sequence with all outputs off. The step number is shown.",
    LOGIC: {
      CYCLE_MS: 100,
      TAGS: [
        push("START", "C1", "Start sequence (NO)"), safe("STOP", "C2", "Stop sequence (NC)"), push("LEVEL_HIGH", "C3", "High level switch (NO)"), push("LEVEL_LOW", "C4", "Low level switch, covered (NO)"),
        out("FILL_VALVE", "C5", "Inlet valve", "DRAIN_VALVE"), out("MIXER", "C6", "Mixer contactor"), out("DRAIN_VALVE", "C7", "Drain valve", "FILL_VALVE"), out("ALARM", "C8", "Step time alarm"),
        result("STEP", "Active step number", "", 0), param("MIX_TIME", "Mixing time", 60, 1, 36000, "s"), param("STEP_MAX", "Maximum fill or drain time", 300, 1, 36000, "s"),
        timer("T_MIX", "Mixing time elapsed"), timer("T_FILL", "Filling time elapsed"), timer("T_DRAIN", "Draining time elapsed"), button("RESET", "Alarm reset"), flag("STEP_FAULT", "Step time exceeded"),
      ],
      RUNGS: [
        { NOTE: "Fault reset", IN: [[[no("RESET")]]], OUT: [reset("STEP_FAULT")] },
        { NOTE: "Transition 0 to 1: start", IN: [[[rise("START"), cmp("EQ", "STEP", 0), nc("STEP_FAULT")]]], OUT: [move("STEP", 1)] },
        { NOTE: "Transition 1 to 2: high level", IN: [[[cmp("EQ", "STEP", 1), no("LEVEL_HIGH")]]], OUT: [move("STEP", 2)] },
        { NOTE: "Step 2: mixing time", IN: [[[cmp("EQ", "STEP", 2)]]], OUT: [ton("T_MIX", "MIX_TIME")] },
        { NOTE: "Transition 2 to 3: mixing time elapsed", IN: [[[cmp("EQ", "STEP", 2), no("T_MIX")]]], OUT: [move("STEP", 3)] },
        { NOTE: "Transition 3 to 0: tank empty", IN: [[[cmp("EQ", "STEP", 3), nc("LEVEL_LOW")]]], OUT: [move("STEP", 0)] },
        { NOTE: "Step 1 time monitoring", IN: [[[cmp("EQ", "STEP", 1)]]], OUT: [ton("T_FILL", "STEP_MAX")] },
        { NOTE: "Step 3 time monitoring", IN: [[[cmp("EQ", "STEP", 3)]]], OUT: [ton("T_DRAIN", "STEP_MAX")] },
        { NOTE: "Step time exceeded", IN: [[[no("T_FILL")], [no("T_DRAIN")]]], OUT: [set("STEP_FAULT")] },
        { NOTE: "Stop or fault: sequence to idle", IN: [[[no("STOP")], [no("STEP_FAULT")]]], OUT: [move("STEP", 0)] },
        { NOTE: "Action of step 1", IN: [[[cmp("EQ", "STEP", 1)]]], OUT: [coil("FILL_VALVE")] },
        { NOTE: "Action of step 2", IN: [[[cmp("EQ", "STEP", 2)]]], OUT: [coil("MIXER")] },
        { NOTE: "Action of step 3", IN: [[[cmp("EQ", "STEP", 3)]]], OUT: [coil("DRAIN_VALVE")] },
        { NOTE: "Alarm", IN: [[[no("STEP_FAULT")]]], OUT: [coil("ALARM")] },
      ],
    },
  },
  {
    ID: "CONVEYOR_LINE", GROUP: "Sequence control", NAME: "Conveyor line, 3 belts", NOTE: "Sequential start of three conveyors against the material flow, with trip of the belts before a stopped one",
    TEXT: "The last belt starts first, then the ones before it, each after the start delay. If a belt trips, all belts that feed it stop at once, so no material piles up. After a trip the line is started again by START.",
    LOGIC: {
      CYCLE_MS: 50,
      TAGS: [
        push("START", "C1", "Start line (NO)"), safe("STOP", "C2", "Stop line (NC)"), safe("OL_1", "C3", "Overload belt 1 (NC)"), safe("OL_2", "C4", "Overload belt 2 (NC)"), safe("OL_3", "C5", "Overload belt 3 (NC)"),
        out("BELT_1", "C6", "Belt 1, feeding end"), out("BELT_2", "C7", "Belt 2"), out("BELT_3", "C8", "Belt 3, discharge end"), out("ALARM", "C9", "Belt overload alarm"),
        param("START_DELAY", "Start delay between belts", 5, 0.5, 120, "s", 1), timer("T_2", "Release belt 2"), timer("T_1", "Release belt 1"), flag("LOCK_1", "Belt 1 tripped"), flag("LOCK_2", "Belt 2 tripped"),
      ],
      RUNGS: [
        { NOTE: "New start clears the trips", IN: [[[rise("START")]]], OUT: [reset("LOCK_1"), reset("LOCK_2")] },
        { NOTE: "Belt 1 trip", IN: [[[no("OL_1")]]], OUT: [set("LOCK_1")] },
        { NOTE: "Belt 2 trip", IN: [[[no("OL_2")]]], OUT: [set("LOCK_2")] },
        { NOTE: "Belt 3 starts first", IN: [[[no("START")], [no("BELT_3")]], [[nc("STOP"), nc("OL_3")]]], OUT: [coil("BELT_3"), ton("T_2", "START_DELAY")] },
        { NOTE: "Belt 2 only while belt 3 runs", IN: [[[no("T_2"), nc("LOCK_2")]]], OUT: [coil("BELT_2"), ton("T_1", "START_DELAY")] },
        { NOTE: "Belt 1 only while belt 2 runs", IN: [[[no("T_1"), nc("LOCK_1")]]], OUT: [coil("BELT_1")] },
        { NOTE: "Overload alarm", IN: [[[no("LOCK_1")], [no("LOCK_2")], [no("OL_3")]]], OUT: [coil("ALARM")] },
      ],
    },
  },
];
