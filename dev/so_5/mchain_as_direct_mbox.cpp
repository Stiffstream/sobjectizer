/*
 * SObjectizer-5
 */

/*!
 * \file
 * \brief Stuff related to mchain_as_direct_mbox functionality.
 *
 * \since v.5.8.7
 */

#include <so_5/mchain_as_direct_mbox.hpp>

namespace so_5::mchain_as_direct_mbox
{

namespace impl
{

//
// redirecting_wrapper_t
//
mbox_id_t
redirecting_wrapper_t::id() const
	{
		return m_id;
	}

void
redirecting_wrapper_t::subscribe_event_handler(
	const std::type_index & /*type_index*/,
	abstract_message_sink_t & /*subscriber*/ )
	{
		SO_5_THROW_EXCEPTION( rc_not_implemented,
				"subscribe_event_handler doesn't supported for "
				"mchain_as_direct_mbox::redirecting_wrapper_t" );
	}

void
redirecting_wrapper_t::unsubscribe_event_handler(
	const std::type_index & /*type_index*/,
	abstract_message_sink_t & /*subscriber*/ ) noexcept
	{
		// Nothing to do.
	}

std::string
redirecting_wrapper_t::query_name() const
	{
		std::ostringstream s;
		s << "<mbox:type=mchain_as_direct_mbox:id=" << m_id << ">";
		return s.str();
	}

mbox_type_t
redirecting_wrapper_t::type() const
	{
		return mbox_type_t::multi_producer_single_consumer;
	}

void
redirecting_wrapper_t::do_deliver_message(
	message_delivery_mode_t delivery_mode,
	const std::type_index & msg_type,
	const message_ref_t & message,
	unsigned int redirection_deep )
	{
		m_chain->do_deliver_message(
				delivery_mode,
				msg_type,
				message,
				redirection_deep );
	}

void
redirecting_wrapper_t::set_delivery_filter(
	const std::type_index & /*msg_type*/,
	const delivery_filter_t & /*filter*/,
	abstract_message_sink_t & /*subscriber*/ )
	{
		SO_5_THROW_EXCEPTION( rc_not_implemented,
				"set_delivery_filter doesn't supported for "
				"mchain_as_direct_mbox::redirecting_wrapper_t" );
	}

void
redirecting_wrapper_t::drop_delivery_filter(
	const std::type_index & /*msg_type*/,
	abstract_message_sink_t & /*subscriber*/ ) noexcept
	{
		// Nothing to do.
	}

so_5::environment_t &
redirecting_wrapper_t::environment() const noexcept
	{
		return m_chain->environment();
	}

redirecting_wrapper_t::redirecting_wrapper_t(
	mbox_id_t id,
	mchain_t chain )
	: m_id{ id }
	, m_chain{ std::move(chain) }
	{}

mchain_t
redirecting_wrapper_t::as_chain() const noexcept
	{
		return m_chain;
	}

} /* namespace impl */

SO_5_FUNC
custom_direct_mbox_factory_t
use_mchain( mchain_t chain )
	{
		return [chain]( partially_constructed_agent_ptr_t, mbox_t orig ) -> mbox_t
			{
				return { new impl::redirecting_wrapper_t{ orig->id(), chain } };
			};
	}

SO_5_FUNC
mchain_t
as_mchain( const so_5::mbox_t & direct_mbox )
	{
std::cout << "as_mchain, pointer_dynamic_cast="
<< dynamic_cast< impl::redirecting_wrapper_t * >(direct_mbox.get())
<< ", reference_dynamic_cast="
<< std::addressof(dynamic_cast< impl::redirecting_wrapper_t & >( *direct_mbox ))
<< std::endl;
		return dynamic_cast< impl::redirecting_wrapper_t & >( *direct_mbox )
				.as_chain();
	}

} /* namespace so_5::mchain_as_direct_mbox */

