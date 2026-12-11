"""Offline vertex numbering for the renderer's direct-mapped view cache.

Only permutes within the linedef/BSP-split partitions: the renderer derives
NOVT flags from that boundary. No coordinates or segment ordering change.
"""
from collections import defaultdict


def cache_order(order, line_count, segs, cache_size):
    if cache_size <= 0 or cache_size & (cache_size - 1):
        raise ValueError('cache size must be a positive power of two')
    if len(set(order)) != len(order) or not 0 <= line_count <= len(order):
        raise ValueError('invalid vertex order or linedef partition')
    # Nearby reuse in BSP leaf order is a conservative proxy for runtime reuse.
    # Weight conflicts along reuse intervals; endpoint pairs also collide during
    # the separate transform and projection cache lookups.
    graph = {v: defaultdict(int) for v in order}
    trace = [v for seg in segs for v in seg[:2]]
    previous = {}
    def edge(a, b, weight):
        if a != b:
            graph[a][b] += weight
            graph[b][a] += weight
    for i, v in enumerate(trace):
        if v not in graph:
            raise ValueError('segment vertex outside vertex table')
        start = previous.get(v)
        if start is not None and i - start <= cache_size * 4:
            for other in set(trace[start + 1:i]):
                edge(v, other, 1)
        previous[v] = i
    for seg in segs:
        edge(seg[0], seg[1], 4)

    result = list(order)
    slot = {v: i % cache_size for i, v in enumerate(result)}
    # Swapping positions keeps each slot's capacity and the NOVT boundary exact.
    # Strict improvements and stable iteration make generation reproducible.
    for _ in range(12):
        changed = False
        for lo, hi in ((0, line_count), (line_count, len(result))):
            for i in range(lo, hi):
                a = result[i]
                sa = slot[a]
                costs = [0] * cache_size
                for v, w in graph[a].items():
                    costs[slot[v]] += w
                best, best_delta = None, 0
                for j in range(i + 1, hi):
                    b = result[j]
                    sb = slot[b]
                    if sa == sb:
                        continue
                    delta = costs[sb] - costs[sa]
                    delta += sum(w * ((slot[v] == sa) - (slot[v] == sb))
                                 for v, w in graph[b].items())
                    delta -= 2 * graph[a].get(b, 0)
                    if delta < best_delta:
                        best, best_delta = j, delta
                if best is not None:
                    b = result[best]
                    slot[a], slot[b] = slot[b], slot[a]
                    result[i], result[best] = b, a
                    changed = True
        if not changed:
            break
    return result
