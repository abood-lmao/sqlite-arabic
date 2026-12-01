from setuptools import setup
from setuptools.dist import Distribution


class BinaryDistribution(Distribution):
    """The package carries a compiled SQLite extension, so wheels are per platform."""

    def has_ext_modules(self):
        return True


setup(distclass=BinaryDistribution)
