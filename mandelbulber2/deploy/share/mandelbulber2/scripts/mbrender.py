#!/usr/bin/env python3
r"""
Mandelbulber v2, a 3D fractal generator  _%}}i*<.       __           _       _
Copyright (C) 2026 Mandelbulber Team   _>]|=||i=i<,    / _\ ___ _ __(_)_ __ | |_ ___
                                       \><||i|=>>%)    \ \ / __| '__| | '_ \| __/ __|
This file is part of Mandelbulber.     )<=i=]=|=i<>    _\ \ (__| |  | | |_) | |_\__ \
The project is licensed under GPLv3,   -<>>=|><|||`    \__/\___|_|  |_| .__/ \__|___/
see also COPYING file in this folder.    ~+{i%+++                     |_|

Authors: Robert Pancoast (rpancoast77@gmail.com)

Renders settings files with Mandelbulber from Python, without a window.

	from mbrender import render
	render('scene.fract', 'scene.png', width=800, height=600, parameters={'N': 20})

Together with the MbSettings class in mbsettings.py settings can be created, changed and rendered
from one script. From the command line:

	python3 mbrender.py scene.fract scene.png

Python 3.6 or newer, standard library only.
"""

import collections
import decimal
import math
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib

__all__ = ['RenderError', 'find_program', 'render']

# file extension of the image: name of the format in Mandelbulber
FORMATS = {'.jpg': 'jpg', '.png': 'png', '.exr': 'exr', '.tiff': 'tiff', '.jxl': 'jxl', '.hdr': 'hdr'}
# formats which are only checked for their first bytes
FIRST_BYTES = {'.exr': b'\x76\x2f\x31\x01', '.jxl': (b'\xff\x0a', b'\0\0\0\x0cJXL '), '.hdr': b'#?'}
# colors of the main parameters; mandelbox_color of the formulas is an ordinary vector
COLOR_NAME = re.compile(r'(?!fractal\d+_)(.*_)?color(_\d+)?$')


class RenderError(RuntimeError):
	"""Mandelbulber is not found, returned an error or made no image."""


def find_program():
	"""Path of the Mandelbulber program.

	The environment variable MANDELBULBER2 has priority. Otherwise the program is searched next to
	this folder (Windows package), in PATH and in the usual folder on macOS.
	"""
	program = os.environ.get('MANDELBULBER2')
	if program:
		return program
	name = 'mandelbulber2.exe' if os.name == 'nt' else 'mandelbulber2'
	folder = os.path.dirname(os.path.abspath(__file__))
	candidates = [os.path.join(folder, '..', name), shutil.which('mandelbulber2'),
		'/Applications/mandelbulber2.app/Contents/MacOS/mandelbulber2']
	for candidate in candidates:
		if candidate and os.path.isfile(candidate):
			return os.path.abspath(candidate)
	raise RenderError('Mandelbulber not found, set the environment variable MANDELBULBER2 to its path')


def _run(program, arguments, timeout):
	# the Windows version looks for its data in the current folder
	result = subprocess.run([program] + arguments, cwd=os.path.dirname(program),
		stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=timeout)
	return result.returncode, result.stdout.decode('utf-8', 'replace')


def _find_decimal_point(program, timeout):
	"""Decimal point of the program, which depends on the system and can be a comma.

	It is taken from the default values which the program lists, for example 0.5 or 0,5.
	"""
	code, output = _run(program, ['--nogui', '--list'], timeout)
	points = collections.Counter(re.findall(r'^\w+=\d+([^\w\s-])\d+\r?$', output, re.MULTILINE))
	if code != 0 or not points or '\ufffd' in points:
		raise RenderError('the decimal point of the program is not known, exit code %d\n%s'
			% (code, output[-2000:]))
	return points.most_common(1)[0][0]


def _has_fraction(value):
	if isinstance(value, (list, tuple)):
		return any(_has_fraction(component) for component in value)
	return isinstance(value, float) and not value.is_integer()


def _value_to_text(name, value, decimal_point):
	if isinstance(value, bool):
		return '1' if value else '0'  # older versions don't know true and false
	if isinstance(value, float):
		if not math.isfinite(value):
			raise RenderError('parameter %s is not a finite number' % name)
		if value.is_integer():
			return str(int(value))
		# without an exponent, because its sign is also different in some languages
		return format(decimal.Decimal(repr(value)), 'f').replace('.', decimal_point)
	if isinstance(value, (list, tuple)):
		if len(value) == 3 and COLOR_NAME.match(name):
			if not all(isinstance(part, int) and 0 <= part <= 65535 for part in value):
				raise RenderError('color %s needs three integers from 0 to 65535' % name)
			return ' '.join('%04x' % part for part in value)  # colors are hexadecimal in the program
		return ' '.join(_value_to_text(name, component, decimal_point) for component in value)
	return str(value)


def _png_problem(file, size):
	if file.read(8) != b'\x89PNG\r\n\x1a\n':
		return 'no PNG header'
	kinds = set()
	while True:
		header = file.read(8)
		if len(header) < 8:
			return 'the end is missing'
		length, kind = struct.unpack('>I4s', header)
		if length > size - file.tell() - 4:
			return 'the end is missing'
		data = file.read(length)
		if struct.unpack('>I', file.read(4))[0] != zlib.crc32(data, zlib.crc32(kind)):
			return 'damaged data'
		kinds.add(kind)
		if kind == b'IEND':
			return None if {b'IHDR', b'IDAT'} <= kinds else 'no image data'


def image_problem(path):
	"""Text which says why the image file is not complete, or None when no problem is found.

	The program can finish without an error although it could not write the whole file, for example
	on a full disk. PNG files are checked completely, JPEG and TIFF files for their end and the other
	formats only for their first bytes.
	"""
	extension = os.path.splitext(path)[1].lower()
	size = os.path.getsize(path)
	with open(path, 'rb') as file:
		if extension == '.png':
			return _png_problem(file, size)
		start = file.read(16)
		if len(start) < 16:
			return 'the file is too short'
		if extension == '.jpg':
			file.seek(-2, os.SEEK_END)
			if not start.startswith(b'\xff\xd8\xff') or file.read(2) != b'\xff\xd9':
				return 'the end is missing'
		elif extension == '.tiff':
			order = '<' if start.startswith(b'II') else '>'
			big = struct.unpack(order + 'H', start[2:4])[0] == 43
			# the position of the directory, which is written after the image data
			directory = struct.unpack(order + 'Q', start[8:])[0] if big else \
				struct.unpack(order + 'I', start[4:8])[0]
			if start[:2] not in (b'II', b'MM') or not 8 <= directory < size:
				return 'the end is missing'
		elif not start.startswith(FIRST_BYTES.get(extension, b'')):
			return 'wrong header'
	return None


def _publish(files):
	"""Moves all files (pairs of source and destination) or, after an error, none of them."""
	for _, destination in files:
		if os.path.isdir(destination):
			raise RenderError('a folder is in the way: ' + destination)
	backup = tempfile.mkdtemp(prefix='.mbrender_old_', dir=os.path.dirname(files[-1][1]))
	created = []  # folders
	moved = []
	try:
		saved = {}
		for number, (_, destination) in enumerate(files):
			if os.path.lexists(destination):
				saved[destination] = os.path.join(backup, str(number))
				shutil.copy2(destination, saved[destination])
		for source, destination in files:
			parent = os.path.dirname(destination)
			if not os.path.isdir(parent):
				os.mkdir(parent)
				created.append(parent)
			os.replace(source, destination)
			moved.append(destination)
	except BaseException as error:
		try:
			for destination in reversed(moved):
				if destination in saved:
					os.replace(saved[destination], destination)
				else:
					os.remove(destination)
			for parent in reversed(created):
				os.rmdir(parent)
		except OSError as second:
			raise RenderError('%s\nThe old files could not be restored (%s), copies are in %s'
				% (error, second, backup))
		shutil.rmtree(backup, ignore_errors=True)
		if isinstance(error, OSError):
			raise RenderError('the image could not be saved, the old files are kept: %s' % error)
		raise
	shutil.rmtree(backup, ignore_errors=True)


def render(settings, image, width=None, height=None, parameters=None, gpu=False, timeout=None,
	program=None):
	"""Renders a settings file to an image file and returns the absolute path of the image.

	settings    path of the settings file (*.fract)
	image       path of the image; its extension selects the format (jpg, png, exr, tiff, jxl, hdr)
	width       width and height of the image, if they should differ from the settings
	parameters  dictionary of main parameters which replace the ones in the settings,
	            for example {'N': 20, 'camera': (0, -3.5, 1), 'DOF_enabled': True}
	            colors have three integers from 0 to 65535: {'fog_color_1': (65535, 0, 0)};
	            text is passed on unchanged, so numbers should not be given as text
	gpu         render with OpenCL on the first graphics card
	timeout     maximum time in seconds, after which subprocess.TimeoutExpired is raised
	program     path of the program, if find_program() should not be used
	"""
	settings = os.path.abspath(settings)
	image = os.path.abspath(image)
	if not os.path.isfile(settings):
		raise RenderError('settings file not found: ' + settings)
	if settings.lower().endswith('.fractlist'):
		# the program would add the list to the saved render queue of the user and start it
		raise RenderError('a queue list can not be rendered to one image: ' + settings)
	extension = os.path.splitext(image)[1].lower()
	if extension not in FORMATS:
		raise RenderError('unknown image format "%s", use one of: %s' % (extension, ' '.join(FORMATS)))

	# preferences of the user can give the main image another name
	overrides = {'color_enabled': True, 'color_postfix': '', 'stereoscopic_in_separate_files': False}
	overrides.update(parameters or {})
	if width is not None:
		overrides['image_width'] = int(width)
	if height is not None:
		overrides['image_height'] = int(height)
	program = os.path.abspath(program or find_program())
	decimal_point = '.'
	if any(_has_fraction(value) for value in overrides.values()):
		decimal_point = _find_decimal_point(program, timeout)
	texts = []
	for name, value in overrides.items():
		text = _value_to_text(name, value, decimal_point)
		if '#' in text or '=' in text or '=' in name:
			raise RenderError('parameter %s can not be given on the command line' % name)
		texts.append('%s=%s' % (name, text))

	arguments = ['--nogui', '--format', FORMATS[extension]]
	if gpu:
		arguments.append('--gpu')
	if texts:
		arguments += ['--override', '#'.join(texts)]

	# The image is rendered to a folder of its own, so that an existing image stays as it is until the
	# new one is complete. There can be more files, for example with other image channels.
	folder, name = os.path.split(image)
	name = os.path.splitext(name)[0] + extension
	with tempfile.TemporaryDirectory(prefix='.mbrender_', dir=folder) as temporary:
		rendered = os.path.join(temporary, name)
		code, output = _run(program, arguments + ['--output', rendered, settings], timeout)
		output = output[-2000:]
		if code != 0 or not os.path.isfile(rendered):
			raise RenderError('no image, exit code %d\n%s' % (code, output))
		files = []
		for path, _, names in os.walk(temporary):  # channels can have their own folders
			for other in sorted(names):
				if other.startswith(os.path.splitext(name)[0] + '_autosave.'):
					continue  # intermediate result
				source = os.path.join(path, other)
				problem = image_problem(source)
				if problem:
					raise RenderError('%s is not complete: %s\n%s' % (other, problem, output))
				if source != rendered:
					files.append((source, os.path.join(folder, os.path.relpath(source, temporary))))
		files.append((rendered, image))  # the main image is the last one
		_publish(files)
	return image


if __name__ == '__main__':
	if len(sys.argv) != 3:
		sys.exit('usage: mbrender.py SETTINGS IMAGE')
	try:
		print(render(sys.argv[1], sys.argv[2]))
	except RenderError as error:
		sys.exit(str(error))
