"""The one exception whose message is meant for whoever makes the mod."""


class ModError(Exception):
    pass


def require(condition, message):
    if not condition:
        raise ModError(message)
