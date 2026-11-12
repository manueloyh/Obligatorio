"""Ejecuta app_init del ELF de la aplicacion final: kernel/heap reales, funciones de port simuladas.
No inicia scheduler, no mide hardware ni comprueba preempcion.
"""
import argparse
import struct
import sys
from pathlib import Path

parser=argparse.ArgumentParser()
parser.add_argument('--elf',type=Path,required=True)
parser.add_argument('--deps',type=Path)
args=parser.parse_args()
if args.deps:
    sys.path.insert(0,str(args.deps.resolve()))
from elftools.elf.elffile import ELFFile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_HOOK_CODE
from unicorn.arm_const import (UC_CPU_ARM_CORTEX_M3, UC_ARM_REG_SP, UC_ARM_REG_LR,
    UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3)

uc=Uc(UC_ARCH_ARM,UC_MODE_THUMB)
uc.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M3)
uc.mem_map(0x08000000,0x100000)
uc.mem_map(0x20000000,0x5000)
uc.mem_map(0xe0000000,0x100000)
with args.elf.open('rb') as stream:
    parsed=ELFFile(stream)
    for section in parsed.iter_sections():
        if section['sh_flags'] & 2 and section['sh_type']!='SHT_NOBITS' and section.data():
            uc.mem_write(section['sh_addr'],section.data())
    symbols={s.name:s['st_value'] for s in parsed.get_section_by_name('.symtab').iter_symbols()}
    members={}
    sizes={}
    for cu in parsed.get_dwarf_info().iter_CUs():
        for die in cu.iter_DIEs():
            if die.tag!='DW_TAG_structure_type' or 'DW_AT_name' not in die.attributes:
                continue
            name=die.attributes['DW_AT_name'].value.decode()
            if name not in ('tskTaskControlBlock','QueueDefinition','os_thread_def','uart_driver'):
                continue
            if 'DW_AT_byte_size' in die.attributes:
                sizes[name]=die.attributes['DW_AT_byte_size'].value
            for member in die.iter_children():
                if member.tag=='DW_TAG_member' and 'DW_AT_data_member_location' in member.attributes:
                    members[name,member.attributes['DW_AT_name'].value.decode()]=member.attributes['DW_AT_data_member_location'].value
if 'app_integracion_init' not in symbols:
    raise SystemExit('Se requiere un ELF de la aplicacion final')
stubs={symbols[name] & ~1: value for name,value in (
    ('port_us015_init',1),('port_boton_init',1),
    ('port_boton_pulsado',0),('port_led_write',0))}
stubs[symbols['port_uart_init'] & ~1]=1
def hook(emulator,address,size,data):
    if address in stubs:
        emulator.reg_write(UC_ARM_REG_R0,stubs[address])
        emulator.reg_write(UC_ARM_REG_PC,emulator.reg_read(UC_ARM_REG_LR))
uc.hook_add(UC_HOOK_CODE,hook)
def call(name,*arguments):
    stack=0x20004ff0
    uc.reg_write(UC_ARM_REG_SP,stack)
    for reg,value in zip((UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3),arguments):
        uc.reg_write(reg,value)
    for index,value in enumerate(arguments[4:]):
        uc.mem_write(stack+4*index,struct.pack('<I',value))
    uc.reg_write(UC_ARM_REG_LR,0x080ff001)
    uc.emu_start(symbols[name] | 1,0x080ff000,count=3000000)
    if uc.reg_read(UC_ARM_REG_PC)!=0x080ff000:
        raise SystemExit('No retorno '+name+'; posible assert o presupuesto de instrucciones')
    return uc.reg_read(UC_ARM_REG_R0)
def read(name):
    return struct.unpack('<I',uc.mem_read(symbols[name],4))[0]
def field(address,structure,member):
    return struct.unpack('<I',uc.mem_read(address+members[structure,member],4))[0]

# Usa el wrapper CMSIS real con su descriptor, antes de app_init como main.
uc.mem_write(0x20004f00,b'defaultTask\0')
descriptor=0x20004e00
uc.mem_write(descriptor,bytes(sizes['os_thread_def']))
for name,value in (('name',0x20004f00),('pthread',symbols['StartDefaultTask']),
                   ('tpriority',0),('instances',0),('stacksize',128)):
    uc.mem_write(descriptor+members['os_thread_def',name],struct.pack('<I',value))
checks=0
def check(condition):
    global checks
    checks+=1
    if not condition: raise AssertionError('Comprobacion de arranque '+str(checks))
default_handle=call('osThreadCreate',descriptor,0)
check(default_handle!=0)
check(field(default_handle,'tskTaskControlBlock','uxPriority')==3)
check(call('app_init')==1)
check(read('uxCurrentNumberOfTasks')==7)
handles=[('s_periodica_handle',2),('s_boton_handle',3),
         ('s_control_handle',1),('s_led_handle',2),
         ('s_uart_rx_handle',1),('s_uart_tx_handle',1)]
for handle,priority in handles:
    check(field(read(handle),'tskTaskControlBlock','uxPriority')==priority)
check(field(read('s_eventos'),'QueueDefinition','uxLength')==4)
check(field(read('s_led_orden'),'QueueDefinition','uxLength')==1)
event_size=field(read('s_eventos'),'QueueDefinition','uxItemSize')
print(f'Cola eventos: elemento {event_size} bytes; estructura RTOS {sizes["QueueDefinition"]} bytes.')
check(event_size==36)
check(field(read('s_w_mailbox'),'QueueDefinition','uxLength')==1)
check(field(read('s_w_mailbox'),'QueueDefinition','uxItemSize')==36)
check(field(read('s_led_orden'),'QueueDefinition','uxItemSize')==4)
tx=field(symbols['s_uart'],'uart_driver','tx')
rx=field(symbols['s_uart'],'uart_driver','rx')
check(field(tx,'QueueDefinition','uxLength')==4)
check(field(tx,'QueueDefinition','uxItemSize')==130)
check(field(rx,'QueueDefinition','uxLength')==64)
check(field(rx,'QueueDefinition','uxItemSize')==8)
free=call('xPortGetFreeHeapSize')
check(free==read('app_heap_libre_tras_init_bytes') and free>0)
minimum=call('xPortGetMinimumEverFreeHeapSize')
check(0<minimum<=free)
print(f'app_init real: {checks} comprobaciones; {len(handles)} tareas de App + defaultTask CMSIS(3); heap libre/minimo {free}/{minimum} bytes.')
print('Kernel/heap reales; ports simulados; sin scheduler ni placa.')
