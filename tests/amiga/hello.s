; Says hello to whoever is named after the command.
;
; vasmm68k_mot -Fhunkexe -nosym -o hello hello.s

        include exec/types.i

_LVOOpenLibrary  equ  -552              ; places in the libraries
_LVOCloseLibrary equ  -414
_LVOPutStr       equ  -948
MAX_NAME        equ     40
RETURN_FAIL     =       20

; call <function>, with the library in a6
call    macro
        jsr     _LVO\1(a6)
        endm

        section code,code

start:  movem.l d2/a2/a6,-(sp)
        clr.b   -1(a0,d0.l)             ; the line break at the end
        move.l  a0,a2
        moveq   #RETURN_FAIL,d2
        move.l  4.w,a6                  ; exec is always here
        lea     dosname(pc),a1
        moveq   #37,d0
        call    OpenLibrary
        tst.l   d0
        beq.s   .done

        move.l  d0,a6
        lea     name,a0
        moveq   #MAX_NAME-2,d0
.copy:  move.b  (a2)+,(a0)+
        dbeq    d0,.copy
        clr.b   (a0)

        move.l  #hello,d1
        call    PutStr
        move.l  #name,d1
        call    PutStr
        move.l  #newline,d1
        call    PutStr

        move.l  a6,a1
        move.l  4.w,a6
        call    CloseLibrary
        moveq   #0,d2
.done:  move.l  d2,d0
        movem.l (sp)+,d2/a2/a6
        rts                             ; with d0 as the return code

dosname:
        dc.b    'dos.library',0
hello:  dc.b    "Hello, ",0
newline:
        dc.b    $0a,0

        section space,bss
name:   ds.b    MAX_NAME
