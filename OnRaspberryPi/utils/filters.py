buffers = {}

def moving_average(name, value, size=5):
    if name not in buffers:
        buffers[name] = []

    buffers[name].append(value)
    if len(buffers[name]) > size:
        buffers[name].pop(0)

    return sum(buffers[name]) / len(buffers[name])
