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

import os
import shutil
import subprocess
import sys
import tempfile

__all__ = ['RenderError', 'find_program', 'render']

# file extension of the image: name of the format in Mandelbulber
FORMATS = {'.jpg': 'jpg', '.png': 'png', '.exr': 'exr', '.tiff': 'tiff', '.jxl': 'jxl', '.hdr': 'hdr'}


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


def _value_to_text(value):
	if isinstance(value, bool):
		return '1' if value else '0'  # older versions don't know true and false
	if isinstance(value, (list, tuple)):
		return ' '.join(_value_to_text(component) for component in value)
	return str(value)


def render(settings, image, width=None, height=None, parameters=None, gpu=False, timeout=None,
	program=None):
	"""Renders a settings file to an image file and returns the absolute path of the image.

	settings    path of the settings file (*.fract)
	image       path of the image; its extension selects the format (jpg, png, exr, tiff, jxl, hdr)
	width       width and height of the image, if they should differ from the settings
	parameters  dictionary of main parameters which replace the ones in the settings,
	            for example {'N': 20, 'camera': (0, -3, 1), 'DOF_enabled': True}
	gpu         render with OpenCL on the first graphics card
	timeout     maximum time in seconds, after which subprocess.TimeoutExpired is raised
	program     path of the program, if find_program() should not be used
	"""
	settings = os.path.abspath(settings)
	image = os.path.abspath(image)
	if not os.path.isfile(settings):
		raise RenderError('settings file not found: ' + settings)
	extension = os.path.splitext(image)[1].lower()
	if extension not in FORMATS:
		raise RenderError('unknown image format "%s", use one of: %s' % (extension, ' '.join(FORMATS)))

	overrides = dict(parameters or {})
	if width is not None:
		overrides['image_width'] = int(width)
	if height is not None:
		overrides['image_height'] = int(height)
	texts = []
	for name, value in overrides.items():
		text = _value_to_text(value)
		if '#' in text or '=' in text or '=' in name:
			raise RenderError('parameter %s can not be given on the command line' % name)
		texts.append('%s=%s' % (name, text))

	program = os.path.abspath(program or find_program())
	command = [program, '--nogui', '--format', FORMATS[extension]]
	if gpu:
		command.append('--gpu')
	if texts:
		command += ['--override', '#'.join(texts)]

	# The image is rendered to a folder of its own, so that an existing image stays as it is until the
	# new one is complete. There can be more files, for example with other image channels.
	folder, name = os.path.split(image)
	name = os.path.splitext(name)[0] + extension
	with tempfile.TemporaryDirectory(prefix='.mbrender_', dir=folder) as temporary:
		rendered = os.path.join(temporary, name)
		# the Windows version looks for its data in the current folder
		result = subprocess.run(command + ['--output', rendered, settings],
			cwd=os.path.dirname(program), stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
			stderr=subprocess.STDOUT, timeout=timeout)
		if result.returncode != 0 or not os.path.isfile(rendered) or not os.path.getsize(rendered):
			raise RenderError('no image, exit code %d\n%s'
				% (result.returncode, result.stdout.decode('utf-8', 'replace')[-2000:]))
		for other in os.listdir(temporary):
			if other != name:
				os.replace(os.path.join(temporary, other), os.path.join(folder, other))
		os.replace(rendered, image)
	return image


if __name__ == '__main__':
	if len(sys.argv) != 3:
		sys.exit('usage: mbrender.py SETTINGS IMAGE')
	try:
		print(render(sys.argv[1], sys.argv[2]))
	except RenderError as error:
		sys.exit(str(error))
