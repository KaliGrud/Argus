; ==============================================================================
; CORE ROUTINE 1: MAIN CONDUCTOR STATE LOOP (NON-BLOCKING POLLING)
; Executed by: Main CPU Core ($0800 Base)
; ==============================================================================
.org $0800

MAIN_SYSTEM_LOOP:
    JSR READ_CONTROLLER         ; Query controller state or input matrix 
    JSR UPDATE_ANIMATION        ; Process real-time UI/background elements

    ; --- POLL CO-PROCESSOR 1: PHYSICS ---
    LDA $8000                   ; Read PHYS_STATUS 
    BPL CHECK_GEOMETRY          ; If Bit 7 is 0 (Idle), pass forward. Do not hang.
    JSR PIPELINE_PHYSICS_DATA   ; If done, stage new vector arrays to Shared RAM

CHECK_GEOMETRY:
    ; --- POLL CO-PROCESSOR 2: GEOMETRY/METRIC ENGINE ---
    LDA $8020                   ; Read GEO_STATUS
    BPL CHECK_GRAPHICS          ; If Bit 7 is 0 (Idle), skip waiting.
    LDA #%10000001              ; Grab output, alert Graphics Core to process buffer
    STA $8030                   ; Assert GRAPHICS_CMD Go flag

CHECK_GRAPHICS:
    JSR STEP_ROTATION_QUAT_TRACK ; Update orientation quaternions incrementally
    JMP MAIN_SYSTEM_LOOP        ; Complete lap. Loop seamlessly.


; ==============================================================================
; CORE ROUTINE 2: PARALLEL VECTOR MEMORY STREAMER
; Executed by: Auxiliary Math Co-Processors (Matrix / Geometry)
; Input: VECTOR_PTR ($20-$21 in ZP) -> Points to target 16-byte Shared RAM vector
;        Y-Register -> Segment Offset Index (0=X, 4=Y, 8=Z, 12=T/W)
; Output: REG_A ($00-$03 in ZP) -> Primed 32-bit fixed-point register workspace
; ==============================================================================
FETCH_8_24:
    LDA ($20), Y                ; Indirect Fetch via Pointer: Base Address + Y
    STA $00                     ; Store into localized Workspace Zero Page Byte 0
    INY                         
    LDA ($20), Y                ; Fetch Byte 1
    STA $01                     
    INY                         
    LDA ($20), Y                ; Fetch Byte 2
    STA $02                     
    INY                         
    LDA ($20), Y                ; Fetch Byte 3 (Integer Segment)
    STA $03                     
    RTS                         ; REG_A is fully loaded for calculation


; ==============================================================================
; CORE ROUTINE 3: CAYLEY TABLE INSTANT INTEGRATION (FINITE GROUPS)
; Executed by: Physics CPU Core (Discrete Phase Transformations)
; Input: X-Register = Group Element 1 ID (0 to 7)
;        Y-Register = Group Element 2 ID (0 to 7)
; Output: Accumulator = Computed Symmetrical Product Element ID
; ==============================================================================
GROUP_MUL_Q8:
    TXA                         ; Move Element 1 to Accumulator
    ASL                         ; Shift Left 3 times to compute table column offset
    ASL                         ; (8x8 Identity Matrix Layout)
    ASL                         
    STY $04                     ; Cache Y-Register in Scratchpad
    CLC                         
    ADC $04                     ; Merge Row Offset with Column Offset
    TAX                         ; X now contains absolute array index 
    LDA CAYLEY_TABLE_Q8, X      ; Direct Absolute Indexed Fetch from Private ROM
    RTS                         

CAYLEY_TABLE_Q8:
    .byte $00, $01, $02, $03, $04, $05, $06, $07  ; Row 0
    .byte $01, $00, $03, $02, $05, $04, $07, $06  ; Row 1
    .byte $02, $03, $01, $00, $06, $07, $05, $04  ; Row 2
    .byte $03, $02, $00, $01, $07, $06, $04, $05  ; Row 3
    .byte $04, $05, $07, $06, $01, $00, $02, $03  ; Row 4
    .byte $05, $04, $06, $07, $00, $01, $03, $02  ; Row 5
    .byte $06, $07, $04, $05, $03, $02, $01, $00  ; Row 6
    .byte $07, $06, $05, $04, $02, $03, $00, $01  ; Row 7


; ==============================================================================
; CORE ROUTINE 4: METRIC TENSOR EXECUTION ROUTER (JUMP TABLE)
; Executed by: Geometry CPU Core
; Input: Shared Memory Value at METRIC_MODE ($8023)
; ==============================================================================
PROCESS_METRIC_BATCH:
    LDA $8023                   ; Inspect metric selector from Main
    ASL                         ; Multiply by 2 for word alignment mapping
    TAX                         
    LDA METRIC_TABLE, X         ; Read target vector Low Byte
    STA $0A                     ; Save to temporary Zero Page Jump Register
    LDA METRIC_TABLE+1, X       ; Read target vector High Byte
    STA $0B                     
    JMP ($000A)                 ; Perform Indirect Jump straight into active geometry space

METRIC_TABLE:
    .word METRIC_EUCLIDEAN      ; Mode 0: Flat 4D Grid Space
    .word METRIC_MINKOWSKI      ; Mode 1: Relativistic Hyperbolic Spacetime
    .word METRIC_HYPERBOLIC     ; Mode 2: Curved Non-Euclidean Space


; ==============================================================================
; CORE ROUTINE 5: PSYCHEDELIC COLOR BLEED (VRAM DECAY LOOP)
; Executed by: Graphics CPU Core (During Vertical Blanking Window)
; Operation: Reads VRAM array, dims colors, avoids full clear to form trails
; ==============================================================================
DECAY_SCREEN:
    LDX #$00                    ; Initialize relative offset pointer
DECAY_LOOP:
    LDA $C000, X                ; Query active pixel out of VRAM bank
    BEQ SKIP_DECAY              ; If pixel color is black ($00), bypass operations
    LSR                         ; Fast logical shift right (Cuts intensity index in half)
    STA $C000, X                ; Punch shifted trailing artifact back to VRAM
SKIP_DECAY:
    INX                         
    BNE DECAY_LOOP              ; Cycle through full 256-byte page boundaries
    RTS                         
