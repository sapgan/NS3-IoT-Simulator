"""Standalone HTML report. All graph data comes from the executed experiment."""
from html import escape
from math import cos, sin, pi
import re

def graph(trace):
    edges = [(int(a),int(b)) for a,b in re.findall(r"^edge (\d+) (\d+)$", trace, re.M)]
    if not edges:
        return ""
    owned = {int(a) for a in re.findall(r"^enroll (\d+) ", trace, re.M)}
    gateways = {int(a) for a in re.findall(r"^gateway \d+ (\d+)$", trace, re.M)}
    nodes = set(n for edge in edges for n in edge)
    levels = [sorted(nodes-owned),sorted(gateways),sorted(owned-gateways)]
    pos = {}
    svg = ['<svg viewBox="0 0 750 348" role="img" aria-label="Station links">']
    colors = ['#153b69','#ab561c','#087765']
    for group,level in enumerate(levels):
        for i,n in enumerate(level):
            angle = 2*pi*i/len(level)
            rx,ry = [(105,53),(205,95),(343,148)][group]
            pos[n] = (375+rx*cos(angle),174+ry*sin(angle),colors[group])
    for a,b in edges:
        x,y,_=pos[a]
        u,v,_=pos[b]
        svg.append(f'<path d="M{x:.1f} {y:.1f}L{u:.1f} {v:.1f}" stroke="#a5bace"/>')
    for n,(x,y,c) in pos.items():
        svg.append(f'<g transform="translate({x:.1f} {y:.1f})"><circle r="14" fill="{c}"/>'
                   f'<text y="4" text-anchor="middle" fill="white" font-size="12">{n}</text></g>')
    return ''.join(svg)+'</svg>'

def render(rows,traces):
    html = ['''<!doctype html><meta charset="utf-8"><title>IoT experiment runs</title>
<style>body{font:16px system-ui;background:#f0f4f8;color:#18304b;margin:4% auto;padding:0 18px;max-width:880px}
section{background:white;padding:24px;margin:24px 0;border-radius:14px}svg{width:100%}
small{letter-spacing:1px}strong{float:right}pre{overflow:auto}meter{width:42%;margin:0 12px}
p{color:#495d72}code{overflow-wrap:anywhere}</style>
<small>NS-3 / CHAPTER 5</small><h1>IoT experiment runs</h1>
<p>Blue validators · Orange gateways · Green endpoints. Links show the station network.
Radio peripherals are excluded. Latencies use the same millisecond scale across runs.</p>''']
    fields = [('registration_ms','Registration'),('replica_commit_ms','Replica commit'),
              ('lookup_ms','Key lookup'),('auth_ms','Authentication')]
    high = max([1]+[r.get(k,0) for r in rows for k,_ in fields])
    for row,trace in zip(rows,traces):
        status = 'PASS' if row['ok'] else 'FAILED'
        html.append(f"<section><strong>{status}</strong><h2>{escape(row['scenario'])}</h2>"
                    f"<code>{escape(row['args'])}</code>")
        if row['error']:
            html.append('<pre>'+escape(row['error'])+'</pre>')
        html.append(graph(trace))
        for key,label in fields:
            if key in row:
                n=row[key]
                html.append(f'<div><meter min="0" max="{high}" value="{n}"></meter>{n:.2f} ms · {label}</div>')
        html.append('<details><summary>Event log and metrics</summary><pre>'+escape(trace)+'</pre></details></section>')
    return ''.join(html)
