# ==============================================================================
# CORE ROUTINE 6: EXTRACTED 8.24 FIXED-POINT BINARY MULTIPLIER GENERATOR
# Insert directly into simple_asm.py to expand code generation support
# ==============================================================================
def assemble_fixed_mul8_24(opcodes):
    """
    Generates compiled machine-code bytes for an 8.24 fixed-point multiply.
    Inputs:  REG_A (ZP $00..$03), REG_B (ZP $04..$07)
    Outputs: Scaled 8.24 Result placed cleanly back inside REG_A ($00..$03)
    Scratch: 64-bit Accumulator Matrix at REG_RES (ZP $08..$0F)
    """
    REG_A, REG_B, REG_RES = 0x00, 0x04, 0x08
    code = []
    
    # 1. Zero out the 64-bit Intermediate Accumulator Area
    code += [opcodes['LDA_IM'], 0x00]
    for i in range(8):
        code += [opcodes['STA_ZP'], REG_RES + i]
        
    # 2. Set Multiplier Bit Execution Loop Counter to 32
    code += [opcodes['LDX_IM'], 32]
    
    # --- BINARY SHIFT & ADD LOOP ENTRY ---
    loop_entry = len(code)
    
    # Shift REG_B Right sequentially to isolate lowest multiplier bit status
    code += [opcodes['LSR_ZP'], REG_B + 3]
    code += [opcodes['ROR_ZP'], REG_B + 2]
    code += [opcodes['ROR_ZP'], REG_B + 1]
    code += [opcodes['ROR_ZP'], REG_B]
    
    # Branch Clear Carry: If zero, do not perform intermediate addition pass
    code += [opcodes['BCC'], 18] # Skips over the 18-byte addition sequence
    
    # Inject Accumulator Pass: Add REG_A into High 32 bits of REG_RES
    code += [opcodes['CLC']]
    for i in range(4):
        code += [opcodes['LDA_ZP'], REG_RES + 4 + i]
        code += [opcodes['ADC_ZP'], REG_A + i]
        code += [opcodes['STA_ZP'], REG_RES + 4 + i]
        
    # Barrel Shift entire 64-bit Accumulator Frame Right by 1 bit
    for i in range(7, -1, -1):
        code += [opcodes['ROR_ZP'], REG_RES + i]
        
    # Decrement Loop Tracker and step backwards until complete
    code += [opcodes['DEX']]
    current_offset = len(code) + 2
    relative_branch = (loop_entry - current_offset) & 0xFF
    code += [opcodes['BNE'], relative_branch]
    # --- END SHIFT & ADD LOOP ---
    
    # 3. CONVERT 64-BIT WORKSPACE INTO FIXED 8.24 EXTRACTION WINDOW
    # Extract index bytes [+2, +3, +4, +5] to shift 24 fractional bits away
    code += [opcodes['LDA_ZP'], REG_RES + 2]; code += [opcodes['STA_ZP'], REG_A + 0]
    code += [opcodes['LDA_ZP'], REG_RES + 3]; code += [opcodes['STA_ZP'], REG_A + 1]
    code += [opcodes['LDA_ZP'], REG_RES + 4]; code += [opcodes['STA_ZP'], REG_A + 2]
    code += [opcodes['LDA_ZP'], REG_RES + 5]; code += [opcodes['STA_ZP'], REG_A + 3]
    
    code += [opcodes['RTS']]
    return code
