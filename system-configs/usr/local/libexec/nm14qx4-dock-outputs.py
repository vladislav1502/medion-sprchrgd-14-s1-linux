"""DRM connector names for the Medion dock services. No EDID or USB ID checks."""
from pathlib import Path
import re

DRM = Path('/sys/class/drm')
PORT = re.compile(r'card[0-9]+-((?:DP|HDMI-[AB]|HDMI|DVI-[AID]|DVI|VGA|USB)-[0-9]+(?:-[0-9]+)*)')
PANEL = 'eDP-1'

def read(path):
    try:
        return path.read_text().strip()
    except OSError:
        return None  # hot removal

def active(root=DRM):
    names=set()
    for port in root.glob('card*-*'):
        match=PORT.fullmatch(port.name)
        if match and read(port/'status')=='connected' and read(port/'enabled')=='enabled':
            names.add(match[1])
    return names

def docked(root=DRM, power=Path('/sys/class/backlight/backlight/bl_power')):
    panels=list(root.glob('card*-eDP-1'))
    return (len(panels)==1 and read(panels[0]/'enabled')=='disabled'
            and read(power)=='4' and bool(active(root)))

def plan(outputs,closed,ports):
    if not closed or PANEL not in outputs or not ports:
        return []
    panel=outputs[PANEL]
    ext={n:o for n,o in outputs.items() if n!=PANEL and o.get('enabled')}
    if not ext or not set(ext).issubset(ports):
        return []
    if not all(o.get('connected') and o.get('currentModeId') for o in ext.values()):
        return []
    def rank(name):
        return (ext[name].get('priority') or 999, name)
    independent=sorted((n for n,o in ext.items() if not o.get('replicationSource')),key=rank)
    clones=sorted((n for n,o in ext.items()
                   if o.get('replicationSource') and o['replicationSource']==panel.get('id')),key=rank)
    if not independent and not clones:
        return []
    primary=(independent or clones)[0]
    commands=[]
    # Only detach mirrors of the disappearing built-in output.
    if clones:
        if not independent:
            commands.append(f'output.{primary}.mirror.none')
        for n in clones:
            if n!=primary:
                commands.append(f'output.{n}.mirror.{primary}')
    if ext[primary].get('priority')!=1:
        commands.append(f'output.{primary}.priority.1')
    # Preserve the relative placement of all active external displays.
    x=min(o['pos']['x'] for o in ext.values())
    y=min(o['pos']['y'] for o in ext.values())
    if x or y:
        for name,o in ext.items():
            pos=o['pos']
            commands.append(f"output.{name}.position.{pos['x']-x},{pos['y']-y}")
    if panel['enabled']:
        commands.append(f'output.{PANEL}.disable')
    return commands

def mains(root=Path('/sys/class/power_supply')):
    # The Qualcomm USB supply reports the charger even with a full battery.
    # HID peripheral batteries and downstream UCSI source ports also have "online".
    return any(read(root/('qcom-battmgr-'+kind)/'online')=='1' for kind in ('usb','ac','wls'))

def quiet_lid(closed, powered, external):
    return closed and powered and not external
