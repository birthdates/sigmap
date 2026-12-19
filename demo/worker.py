# Sample Python service for sigmap demo

class TaskQueue:
    def __init__(self, max_size: int = 64):
        self.max_size = max_size
        self.items = []

    def push(self, item):
        if len(self.items) >= self.max_size:
            raise OverflowError("queue full")
        self.items.append(item)

    def drain(self):
        # FIXME: add backpressure metrics export
        out = list(self.items)
        self.items.clear()
        return out
