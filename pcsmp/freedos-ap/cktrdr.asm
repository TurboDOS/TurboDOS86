; CKTRDR - drives of the TurboDOS master and of tdfsd for FreeDOS on an
; application processor (AP) of a TurboDOS86 PC.
;
; This is TPCRDR of the tpcnet repository with another link: the messages go
; through the CKTSMP rings in shared memory to the master instead of through a
; packet driver to tdfsd. All of the rest is in tpcnet, src/tpcrdr.asm.
; cktlink.inc is the link, cktinst.inc its part of the installation.
;
; Assemble: nasm -f bin -i /path/to/tpcnet/src/ -i ./ -o CKTRDR.COM cktrdr.asm

%define CKTSMP
%include "tpcrdr.asm"
%ifndef CKTLINK
%error "this tpcnet is too old: its tpcrdr.asm doesn't know CKTSMP"
%endif
