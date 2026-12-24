//! wgpu renderer (from Vitrina): one pipeline, a glyph atlas, image textures. A canvas is a window's surface, or off-screen
//! with its frame read back (pictures for tests, without any window).
use crate::draw::{Inst, Picture};
use crate::text::{Upload, ATLAS};
use std::{collections::HashMap, sync::Arc};

pub struct ImgData {
    pub w: u32,
    pub h: u32,
    pub rgba: Vec<u8>,
    pub gen: u64,
}

struct ImgTex {
    gen: u64,
    tex: wgpu::Texture,
    bg: wgpu::BindGroup,
}

enum Out {
    #[allow(dead_code)]
    Surface { surface: wgpu::Surface<'static>, config: wgpu::SurfaceConfiguration },
    #[allow(dead_code)]
    Offscreen { tex: wgpu::Texture, buf: wgpu::Buffer, w: u32, h: u32 },
}

pub struct Canvas {
    out: Out,
    /// Off-screen canvases: the last frame, BGRA premultiplied, tightly packed rows.
    pub pixels: Vec<u8>,
    uniform: wgpu::Buffer,
    bg0: wgpu::BindGroup,
    inst_buf: wgpu::Buffer,
    inst_cap: u64,
}

pub struct Gpu {
    instance: wgpu::Instance,
    adapter: wgpu::Adapter,
    device: wgpu::Device,
    queue: wgpu::Queue,
    bgl0: wgpu::BindGroupLayout,
    bgl1: wgpu::BindGroupLayout,
    atlas: wgpu::Texture,
    atlas_view: wgpu::TextureView,
    sampler: wgpu::Sampler,
    dummy_bg: wgpu::BindGroup,
    pipeline: Option<(wgpu::TextureFormat, wgpu::RenderPipeline)>,
    images: HashMap<u64, ImgTex>,
    views: HashMap<u64, wgpu::BindGroup>,
}
/// what an app needs to draw pictures of its own (a 3D map): they are shown with `Painter::image` under their id
pub struct Gfx<'a> { pub device: &'a wgpu::Device, pub queue: &'a wgpu::Queue, pub adapter: &'a wgpu::Adapter, bgl1: &'a wgpu::BindGroupLayout, views: &'a mut HashMap<u64, wgpu::BindGroup> }
impl Gfx<'_> {
    pub fn show(&mut self, id: u64, view: &wgpu::TextureView) {
        let bg = self.device.create_bind_group(&wgpu::BindGroupDescriptor { label: Some("view_bg"), layout: self.bgl1, entries: &[wgpu::BindGroupEntry { binding: 0, resource: wgpu::BindingResource::TextureView(view) }] });
        self.views.insert(id, bg);
    }
}

impl Gpu {
    /// GLO_GPU=<n> takes the n-th card (they are listed in the log); a window asks for one that can show it.
    fn pick(backends: wgpu::Backends, window: Option<&Arc<winit::window::Window>>) -> Option<(wgpu::Instance, wgpu::Adapter)> {
        let instance = wgpu::Instance::new(&wgpu::InstanceDescriptor { backends, ..Default::default() });
        if let Some(n) = std::env::var("GLO_GPU").ok().and_then(|v| v.parse::<usize>().ok()) {
            let mut v = instance.enumerate_adapters(backends);
            if n < v.len() { return Some((instance, v.swap_remove(n))); }
        }
        let surface = window.and_then(|w| instance.create_surface(w.clone()).ok());
        let o = wgpu::RequestAdapterOptions { power_preference: wgpu::PowerPreference::LowPower, compatible_surface: surface.as_ref(), force_fallback_adapter: false };
        let adapter = pollster::block_on(instance.request_adapter(&o)).ok()?;
        drop(surface);
        Some((instance, adapter))
    }
    pub fn new(window: Option<&Arc<winit::window::Window>>) -> Result<Gpu, String> {
        // DirectX 12 first on Windows (no Vulkan loader to scan), Vulkan elsewhere; anything else as a fallback
        let first = if cfg!(windows) && std::env::var_os("GLO_VULKAN").is_none() { wgpu::Backends::DX12 } else { wgpu::Backends::VULKAN };
        let (instance, adapter) = Self::pick(first, window).or_else(|| Self::pick(wgpu::Backends::all() - first, window)).ok_or("No graphics card with DirectX 12 or Vulkan was found.")?;
        let (device, queue) = pollster::block_on(adapter.request_device(&wgpu::DeviceDescriptor {
            label: Some("glo"),
            required_features: adapter.features() & wgpu::Features::TEXTURE_COMPRESSION_BC,
            required_limits: wgpu::Limits::downlevel_defaults().using_resolution(adapter.limits()),
            ..Default::default()
        }))
        .map_err(|e| format!("graphics: {e}"))?;

        let bgl0 = device.create_bind_group_layout(&wgpu::BindGroupLayoutDescriptor {
            label: Some("bgl0"),
            entries: &[
                wgpu::BindGroupLayoutEntry {
                    binding: 0,
                    visibility: wgpu::ShaderStages::VERTEX_FRAGMENT,
                    ty: wgpu::BindingType::Buffer {
                        ty: wgpu::BufferBindingType::Uniform,
                        has_dynamic_offset: false,
                        min_binding_size: None,
                    },
                    count: None,
                },
                wgpu::BindGroupLayoutEntry {
                    binding: 1,
                    visibility: wgpu::ShaderStages::FRAGMENT,
                    ty: wgpu::BindingType::Texture {
                        sample_type: wgpu::TextureSampleType::Float { filterable: true },
                        view_dimension: wgpu::TextureViewDimension::D2,
                        multisampled: false,
                    },
                    count: None,
                },
                wgpu::BindGroupLayoutEntry {
                    binding: 2,
                    visibility: wgpu::ShaderStages::FRAGMENT,
                    ty: wgpu::BindingType::Sampler(wgpu::SamplerBindingType::Filtering),
                    count: None,
                },
            ],
        });
        let bgl1 = device.create_bind_group_layout(&wgpu::BindGroupLayoutDescriptor {
            label: Some("bgl1"),
            entries: &[wgpu::BindGroupLayoutEntry {
                binding: 0,
                visibility: wgpu::ShaderStages::FRAGMENT,
                ty: wgpu::BindingType::Texture {
                    sample_type: wgpu::TextureSampleType::Float { filterable: true },
                    view_dimension: wgpu::TextureViewDimension::D2,
                    multisampled: false,
                },
                count: None,
            }],
        });
        let atlas = device.create_texture(&wgpu::TextureDescriptor {
            label: Some("atlas"),
            size: wgpu::Extent3d { width: ATLAS, height: ATLAS, depth_or_array_layers: 1 },
            mip_level_count: 1,
            sample_count: 1,
            dimension: wgpu::TextureDimension::D2,
            format: wgpu::TextureFormat::R8Unorm,
            usage: wgpu::TextureUsages::TEXTURE_BINDING | wgpu::TextureUsages::COPY_DST,
            view_formats: &[],
        });
        let atlas_view = atlas.create_view(&Default::default());
        let sampler = device.create_sampler(&wgpu::SamplerDescriptor {
            mag_filter: wgpu::FilterMode::Linear,
            min_filter: wgpu::FilterMode::Linear,
            address_mode_u: wgpu::AddressMode::ClampToEdge,
            address_mode_v: wgpu::AddressMode::ClampToEdge,
            ..Default::default()
        });
        let mut gpu = Gpu {
            dummy_bg: Self::make_img_bg(&device, &queue, &bgl1, 1, 1, &[255, 255, 255, 255]).1,
            instance,
            adapter,
            device,
            queue,
            bgl0,
            bgl1,
            atlas,
            atlas_view,
            sampler,
            pipeline: None,
            images: HashMap::new(),
            views: HashMap::new(),
        };
        gpu.images.clear();
        Ok(gpu)
    }
    pub fn gfx(&mut self) -> Gfx<'_> { Gfx { device: &self.device, queue: &self.queue, adapter: &self.adapter, bgl1: &self.bgl1, views: &mut self.views } }
    pub fn name(&self) -> String { let i = self.adapter.get_info(); format!("{} ({:?})", i.name, i.backend) }

    fn make_img_bg(
        device: &wgpu::Device,
        queue: &wgpu::Queue,
        bgl1: &wgpu::BindGroupLayout,
        w: u32,
        h: u32,
        rgba: &[u8],
    ) -> (wgpu::Texture, wgpu::BindGroup) {
        let size = wgpu::Extent3d { width: w, height: h, depth_or_array_layers: 1 };
        let tex = device.create_texture(&wgpu::TextureDescriptor {
            label: Some("img"),
            size,
            mip_level_count: 1,
            sample_count: 1,
            dimension: wgpu::TextureDimension::D2,
            format: wgpu::TextureFormat::Rgba8Unorm,
            usage: wgpu::TextureUsages::TEXTURE_BINDING | wgpu::TextureUsages::COPY_DST,
            view_formats: &[],
        });
        queue.write_texture(
            wgpu::TexelCopyTextureInfo {
                texture: &tex,
                mip_level: 0,
                origin: wgpu::Origin3d::ZERO,
                aspect: wgpu::TextureAspect::All,
            },
            rgba,
            wgpu::TexelCopyBufferLayout { offset: 0, bytes_per_row: Some(4 * w), rows_per_image: Some(h) },
            size,
        );
        let view = tex.create_view(&Default::default());
        let bg = device.create_bind_group(&wgpu::BindGroupDescriptor {
            label: Some("img_bg"),
            layout: bgl1,
            entries: &[wgpu::BindGroupEntry { binding: 0, resource: wgpu::BindingResource::TextureView(&view) }],
        });
        (tex, bg)
    }

    fn ensure_pipeline(&mut self, format: wgpu::TextureFormat) {
        if matches!(&self.pipeline, Some((f, _)) if *f == format) {
            return;
        }
        let shader = self.device.create_shader_module(wgpu::ShaderModuleDescriptor {
            label: Some("shader.wgsl"),
            source: wgpu::ShaderSource::Wgsl(include_str!("shader.wgsl").into()),
        });
        let layout = self.device.create_pipeline_layout(&wgpu::PipelineLayoutDescriptor {
            label: Some("layout"),
            bind_group_layouts: &[&self.bgl0, &self.bgl1],
            push_constant_ranges: &[],
        });
        let attrs = wgpu::vertex_attr_array![
            0 => Float32x4, 1 => Float32x4, 2 => Float32x4, 3 => Float32x4,
            4 => Float32x4, 5 => Float32x4, 6 => Float32x4, 7 => Float32x4
        ];
        let pipeline = self.device.create_render_pipeline(&wgpu::RenderPipelineDescriptor {
            label: Some("sdf"),
            layout: Some(&layout),
            vertex: wgpu::VertexState {
                module: &shader,
                entry_point: Some("vs"),
                compilation_options: Default::default(),
                buffers: &[wgpu::VertexBufferLayout {
                    array_stride: std::mem::size_of::<Inst>() as u64,
                    step_mode: wgpu::VertexStepMode::Instance,
                    attributes: &attrs,
                }],
            },
            fragment: Some(wgpu::FragmentState {
                module: &shader,
                entry_point: Some("fs"),
                compilation_options: Default::default(),
                targets: &[Some(wgpu::ColorTargetState {
                    format,
                    blend: Some(wgpu::BlendState::PREMULTIPLIED_ALPHA_BLENDING),
                    write_mask: wgpu::ColorWrites::ALL,
                })],
            }),
            primitive: wgpu::PrimitiveState::default(),
            depth_stencil: None,
            multisample: wgpu::MultisampleState::default(),
            multiview: None,
            cache: None,
        });
        self.pipeline = Some((format, pipeline));
    }

    pub fn window_canvas(&mut self, window: &Arc<winit::window::Window>, w: u32, h: u32) -> Result<Canvas, String> {
        let surf = self.instance.create_surface(window.clone()).map_err(|e| e.to_string())?;
        let caps = surf.get_capabilities(&self.adapter);
        let format = caps
            .formats
            .iter()
            .copied()
            .find(|f| matches!(f, wgpu::TextureFormat::Bgra8Unorm | wgpu::TextureFormat::Rgba8Unorm))
            .unwrap_or(caps.formats[0]);
        let alpha_mode = caps.alpha_modes[0];
        let present_mode = wgpu::PresentMode::Fifo;
        let config = wgpu::SurfaceConfiguration {
            usage: wgpu::TextureUsages::RENDER_ATTACHMENT,
            format,
            width: w.max(1),
            height: h.max(1),
            present_mode,
            desired_maximum_frame_latency: 2,
            alpha_mode,
            view_formats: vec![],
        };
        surf.configure(&self.device, &config);
        self.ensure_pipeline(format);
        Ok(self.make_canvas(Out::Surface { surface: surf, config }))
    }

    /// Creates an off-screen canvas whose frames are read back into `Canvas::pixels`.
    #[allow(dead_code)]
    pub fn create_offscreen(&mut self, w: u32, h: u32) -> Canvas {
        let format = wgpu::TextureFormat::Bgra8Unorm;
        self.ensure_pipeline(format);
        let (tex, buf) = self.offscreen_targets(w.max(1), h.max(1));
        self.make_canvas(Out::Offscreen { tex, buf, w: w.max(1), h: h.max(1) })
    }

    fn offscreen_targets(&self, w: u32, h: u32) -> (wgpu::Texture, wgpu::Buffer) {
        let tex = self.device.create_texture(&wgpu::TextureDescriptor {
            label: Some("offscreen"),
            size: wgpu::Extent3d { width: w, height: h, depth_or_array_layers: 1 },
            mip_level_count: 1,
            sample_count: 1,
            dimension: wgpu::TextureDimension::D2,
            format: wgpu::TextureFormat::Bgra8Unorm,
            usage: wgpu::TextureUsages::RENDER_ATTACHMENT | wgpu::TextureUsages::COPY_SRC,
            view_formats: &[],
        });
        let buf = self.device.create_buffer(&wgpu::BufferDescriptor {
            label: Some("readback"),
            size: padded_row(w) as u64 * h as u64,
            usage: wgpu::BufferUsages::COPY_DST | wgpu::BufferUsages::MAP_READ,
            mapped_at_creation: false,
        });
        (tex, buf)
    }

    fn make_canvas(&self, out: Out) -> Canvas {
        let uniform = self.device.create_buffer(&wgpu::BufferDescriptor {
            label: Some("globals"),
            size: 16,
            usage: wgpu::BufferUsages::UNIFORM | wgpu::BufferUsages::COPY_DST,
            mapped_at_creation: false,
        });
        let bg0 = self.device.create_bind_group(&wgpu::BindGroupDescriptor {
            label: Some("bg0"),
            layout: &self.bgl0,
            entries: &[
                wgpu::BindGroupEntry { binding: 0, resource: uniform.as_entire_binding() },
                wgpu::BindGroupEntry { binding: 1, resource: wgpu::BindingResource::TextureView(&self.atlas_view) },
                wgpu::BindGroupEntry { binding: 2, resource: wgpu::BindingResource::Sampler(&self.sampler) },
            ],
        });
        let inst_cap = 4096;
        let inst_buf = self.device.create_buffer(&wgpu::BufferDescriptor {
            label: Some("inst"),
            size: inst_cap * std::mem::size_of::<Inst>() as u64,
            usage: wgpu::BufferUsages::VERTEX | wgpu::BufferUsages::COPY_DST,
            mapped_at_creation: false,
        });
        Canvas { out, pixels: Vec::new(), uniform, bg0, inst_buf, inst_cap }
    }

    pub fn resize(&self, c: &mut Canvas, w: u32, h: u32) {
        let (w, h) = (w.max(1), h.max(1));
        match &mut c.out {
            Out::Surface { surface, config } => {
                if config.width != w || config.height != h {
                    config.width = w;
                    config.height = h;
                    surface.configure(&self.device, config);
                }
            }
            Out::Offscreen { w: ow, h: oh, .. } => {
                if *ow != w || *oh != h {
                    let (tex, buf) = self.offscreen_targets(w, h);
                    c.out = Out::Offscreen { tex, buf, w, h };
                    c.pixels.clear();
                }
            }
        }
    }

    fn upload_atlas(&self, ups: &[Upload]) {
        for u in ups {
            self.queue.write_texture(
                wgpu::TexelCopyTextureInfo {
                    texture: &self.atlas,
                    mip_level: 0,
                    origin: wgpu::Origin3d { x: u.x, y: u.y, z: 0 },
                    aspect: wgpu::TextureAspect::All,
                },
                &u.data,
                wgpu::TexelCopyBufferLayout { offset: 0, bytes_per_row: Some(u.w), rows_per_image: Some(u.h) },
                wgpu::Extent3d { width: u.w, height: u.h, depth_or_array_layers: 1 },
            );
        }
    }

    pub fn sync_images(&mut self, store: &HashMap<u64, ImgData>) {
        for (id, d) in store {
            let stale = self.images.get(id).map(|t| t.gen != d.gen).unwrap_or(true);
            if !stale || d.w == 0 || d.h == 0 { continue; }
            if let Some(t) = self.images.get_mut(id).filter(|t| t.tex.width() == d.w && t.tex.height() == d.h) {   // the next picture of a video
                t.gen = d.gen;
                self.queue.write_texture(t.tex.as_image_copy(), &d.rgba, wgpu::TexelCopyBufferLayout { offset: 0, bytes_per_row: Some(4 * d.w), rows_per_image: Some(d.h) }, t.tex.size());
            } else {
                let (tex, bg) = Self::make_img_bg(&self.device, &self.queue, &self.bgl1, d.w, d.h, &d.rgba);
                self.images.insert(*id, ImgTex { gen: d.gen, tex, bg });
            }
        }
        self.images.retain(|id, _| store.contains_key(id));
    }

    pub fn render(&mut self, c: &mut Canvas, p: &Picture) {
        self.upload_atlas(&p.uploads);
        let (frame, size) = match &c.out {
            Out::Surface { surface, config } => {
                let f = match surface.get_current_texture() {
                    Ok(f) => f,
                    Err(e) => {
                        if matches!(e, wgpu::SurfaceError::OutOfMemory) { return; }
                        surface.configure(&self.device, config);
                        match surface.get_current_texture() {
                            Ok(f) => f,
                            Err(_) => return,
                        }
                    }
                };
                (Some(f), (config.width, config.height))
            }
            Out::Offscreen { w, h, .. } => (None, (*w, *h)),
        };
        let n = p.insts.len() as u64;
        if n > c.inst_cap {
            c.inst_cap = n.next_power_of_two();
            c.inst_buf = self.device.create_buffer(&wgpu::BufferDescriptor {
                label: Some("inst"),
                size: c.inst_cap * std::mem::size_of::<Inst>() as u64,
                usage: wgpu::BufferUsages::VERTEX | wgpu::BufferUsages::COPY_DST,
                mapped_at_creation: false,
            });
        }
        if n > 0 {
            self.queue.write_buffer(&c.inst_buf, 0, bytemuck::cast_slice(&p.insts));
        }
        let g: [f32; 4] = [size.0 as f32, size.1 as f32, 0.0, 0.0];
        self.queue.write_buffer(&c.uniform, 0, bytemuck::cast_slice(&g));
        let view = match (&frame, &c.out) {
            (Some(f), _) => f.texture.create_view(&Default::default()),
            (None, Out::Offscreen { tex, .. }) => tex.create_view(&Default::default()),
            _ => return,
        };
        let mut enc = self.device.create_command_encoder(&Default::default());
        {
            let mut rp = enc.begin_render_pass(&wgpu::RenderPassDescriptor {
                label: Some("main"),
                color_attachments: &[Some(wgpu::RenderPassColorAttachment {
                    view: &view,
                    depth_slice: None,
                    resolve_target: None,
                    ops: wgpu::Operations { load: wgpu::LoadOp::Clear(wgpu::Color::TRANSPARENT), store: wgpu::StoreOp::Store },
                })],
                ..Default::default()
            });
            if n > 0 {
                let pipe = &self.pipeline.as_ref().unwrap().1;
                rp.set_pipeline(pipe);
                rp.set_bind_group(0, &c.bg0, &[]);
                rp.set_vertex_buffer(0, c.inst_buf.slice(..));
                for b in &p.batches {
                    let bg = match b.image {
                        None => &self.dummy_bg,
                        Some(id) => match self.images.get(&id).map(|t| &t.bg).or_else(|| self.views.get(&id)) {
                            Some(t) => t,
                            None => continue,
                        },
                    };
                    rp.set_bind_group(1, bg, &[]);
                    rp.draw(0..6, b.start..b.end);
                }
            }
        }
        if let Out::Offscreen { tex, buf, w, h } = &c.out {
            enc.copy_texture_to_buffer(
                wgpu::TexelCopyTextureInfo { texture: tex, mip_level: 0, origin: wgpu::Origin3d::ZERO, aspect: wgpu::TextureAspect::All },
                wgpu::TexelCopyBufferInfo {
                    buffer: buf,
                    layout: wgpu::TexelCopyBufferLayout { offset: 0, bytes_per_row: Some(padded_row(*w)), rows_per_image: Some(*h) },
                },
                wgpu::Extent3d { width: *w, height: *h, depth_or_array_layers: 1 },
            );
        }
        self.queue.submit(Some(enc.finish()));
        match (frame, &c.out) {
            (Some(f), _) => f.present(),
            (None, Out::Offscreen { buf, w, h, .. }) => {
                let slice = buf.slice(..);
                slice.map_async(wgpu::MapMode::Read, |_| {});
                let _ = self.device.poll(wgpu::PollType::wait_indefinitely());
                let (w, h) = (*w as usize, *h as usize);
                let pr = padded_row(w as u32) as usize;
                {
                    let data = slice.get_mapped_range();
                    c.pixels.resize(w * h * 4, 0);
                    for y in 0..h {
                        c.pixels[y * w * 4..(y + 1) * w * 4].copy_from_slice(&data[y * pr..y * pr + w * 4]);
                    }
                }
                buf.unmap();
            }
            _ => {}
        }
    }
}

/// Bytes per row of a read-back buffer (wgpu wants multiples of 256).
fn padded_row(w: u32) -> u32 {
    (w * 4 + 255) / 256 * 256
}
